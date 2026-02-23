#ifdef _WIN32
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "Ws2_32.lib")
#else
#error This minimal guard example currently targets Windows (FXServer on Windows host).
#endif

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>

namespace {

constexpr int kPort = 31892;
constexpr int kBacklog = 64;
constexpr int kReadBuffer = 8192;

double clampDouble(double v, double lo, double hi) {
    return std::max(lo, std::min(v, hi));
}

std::string urlDecode(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    for (std::size_t i = 0; i < in.size(); ++i) {
        if (in[i] == '%' && i + 2 < in.size()) {
            char hex[3] = {in[i + 1], in[i + 2], '\0'};
            char* endPtr = nullptr;
            long val = std::strtol(hex, &endPtr, 16);
            if (endPtr && *endPtr == '\0') {
                out.push_back(static_cast<char>(val));
                i += 2;
                continue;
            }
        }
        if (in[i] == '+') {
            out.push_back(' ');
        } else {
            out.push_back(in[i]);
        }
    }
    return out;
}

std::unordered_map<std::string, std::string> parseQuery(const std::string& query) {
    std::unordered_map<std::string, std::string> kv;
    std::size_t start = 0;
    while (start < query.size()) {
        std::size_t amp = query.find('&', start);
        if (amp == std::string::npos) {
            amp = query.size();
        }
        std::string pair = query.substr(start, amp - start);
        std::size_t eq = pair.find('=');
        if (eq != std::string::npos) {
            std::string key = urlDecode(pair.substr(0, eq));
            std::string value = urlDecode(pair.substr(eq + 1));
            kv[key] = value;
        }
        start = amp + 1;
    }
    return kv;
}

double getDouble(const std::unordered_map<std::string, std::string>& kv, const char* key, double defVal) {
    auto it = kv.find(key);
    if (it == kv.end()) {
        return defVal;
    }
    char* endPtr = nullptr;
    double v = std::strtod(it->second.c_str(), &endPtr);
    if (!endPtr || *endPtr != '\0') {
        return defVal;
    }
    return v;
}

int getInt(const std::unordered_map<std::string, std::string>& kv, const char* key, int defVal) {
    auto it = kv.find(key);
    if (it == kv.end()) {
        return defVal;
    }
    char* endPtr = nullptr;
    long v = std::strtol(it->second.c_str(), &endPtr, 10);
    if (!endPtr || *endPtr != '\0') {
        return defVal;
    }
    return static_cast<int>(v);
}

std::string makeHttpResponse(int code, const std::string& body) {
    std::ostringstream oss;
    oss << "HTTP/1.1 " << code << (code == 200 ? " OK" : " ERROR") << "\r\n";
    oss << "Content-Type: application/json\r\n";
    oss << "Connection: close\r\n";
    oss << "Content-Length: " << body.size() << "\r\n\r\n";
    oss << body;
    return oss.str();
}

std::string scoreResponse(const std::unordered_map<std::string, std::string>& kv) {
    const double speed = getDouble(kv, "speed", 0.0);
    const double vertical = getDouble(kv, "vertical", 0.0);
    const double step = getDouble(kv, "step", 0.0);
    const int ping = getInt(kv, "ping", 0);
    double suspicion = getDouble(kv, "suspicion", 0.0);
    const int events = getInt(kv, "events", 0);
    const int rubberbands = getInt(kv, "rubberbands", 0);

    constexpr double maxPing = 140.0;
    constexpr double maxSpeed = 12.8;
    constexpr double maxVertical = 7.8;
    constexpr double maxStep = 6.2;
    constexpr double suspicionDecay = 8.0;
    constexpr double suspicionMax = 200.0;

    double delta = 0.0;
    std::string reason = "stable";

    if (ping > maxPing) {
        suspicion = std::max(0.0, suspicion - (suspicionDecay * 1.5));
        reason = "high_ping";
    } else {
        if (speed > maxSpeed) {
            delta += ((speed - maxSpeed) * 0.9 + 18.0);
            reason = "speed";
        }
        if (vertical > maxVertical) {
            delta += ((vertical - maxVertical) * 1.0 + 16.0);
            reason = (reason == "stable" ? "vertical" : "mixed");
        }
        if (step > maxStep) {
            delta += ((step - maxStep) * 1.2 + 20.0);
            reason = (reason == "stable" ? "step" : "mixed");
        }
        if (delta > 0.0) {
            suspicion = std::min(suspicionMax, suspicion + delta);
        } else {
            suspicion = std::max(0.0, suspicion - suspicionDecay);
        }
    }

    const double speedRisk = clampDouble((speed - maxSpeed) / 6.0, 0.0, 1.0);
    const double verticalRisk = clampDouble((vertical - maxVertical) / 4.0, 0.0, 1.0);
    const double stepRisk = clampDouble((step - maxStep) / 6.0, 0.0, 1.0);
    const double suspicionRisk = clampDouble(suspicion / 170.0, 0.0, 1.0);
    const double confidence = clampDouble((suspicionRisk * 0.55) + (speedRisk * 0.2) + (verticalRisk * 0.15) + (stepRisk * 0.1), 0.0, 1.0);

    const int flag = (suspicion >= 70.0 && events >= 2) ? 1 : 0;
    const int rubberband = (suspicion >= 95.0 && events >= 3) ? 1 : 0;
    const int ban = (suspicion >= 145.0 && events >= 5 && rubberbands >= 2 && confidence >= 0.82) ? 1 : 0;

    std::ostringstream body;
    body.setf(std::ios::fixed);
    body.precision(4);
    body << "{"
         << "\"ok\":true,"
         << "\"suspicion\":" << suspicion << ","
         << "\"delta\":" << delta << ","
         << "\"confidence\":" << confidence << ","
         << "\"flag\":" << flag << ","
         << "\"rubberband\":" << rubberband << ","
         << "\"ban\":" << ban << ","
         << "\"reason\":\"" << reason << "\""
         << "}";
    return body.str();
}

void handleClient(SOCKET client) {
    char buffer[kReadBuffer];
    int received = recv(client, buffer, sizeof(buffer) - 1, 0);
    if (received <= 0) {
        closesocket(client);
        return;
    }
    buffer[received] = '\0';
    std::string req(buffer);

    std::size_t lineEnd = req.find("\r\n");
    if (lineEnd == std::string::npos) {
        closesocket(client);
        return;
    }
    std::string firstLine = req.substr(0, lineEnd);

    std::string responseBody;
    int statusCode = 200;

    if (firstLine.rfind("GET /health", 0) == 0) {
        responseBody = "{\"ok\":true,\"service\":\"kimtaesik_noclip_guard\"}";
    } else if (firstLine.rfind("GET /score", 0) == 0) {
        std::size_t qPos = firstLine.find('?');
        std::string query;
        if (qPos != std::string::npos) {
            std::size_t httpPos = firstLine.find(" HTTP/");
            if (httpPos != std::string::npos && httpPos > qPos) {
                query = firstLine.substr(qPos + 1, httpPos - (qPos + 1));
            }
        }
        auto kv = parseQuery(query);
        responseBody = scoreResponse(kv);
    } else {
        statusCode = 404;
        responseBody = "{\"ok\":false,\"error\":\"not_found\"}";
    }

    std::string response = makeHttpResponse(statusCode, responseBody);
    send(client, response.c_str(), static_cast<int>(response.size()), 0);
    closesocket(client);
}

} // namespace

int main() {
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "WSAStartup failed\n";
        return 1;
    }

    SOCKET serverSock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (serverSock == INVALID_SOCKET) {
        std::cerr << "socket() failed\n";
        WSACleanup();
        return 1;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(kPort);
    addr.sin_addr.s_addr = inet_addr("127.0.0.1");

    int reuse = 1;
    setsockopt(serverSock, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    if (bind(serverSock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        std::cerr << "bind() failed on 127.0.0.1:" << kPort << "\n";
        closesocket(serverSock);
        WSACleanup();
        return 1;
    }

    if (listen(serverSock, kBacklog) == SOCKET_ERROR) {
        std::cerr << "listen() failed\n";
        closesocket(serverSock);
        WSACleanup();
        return 1;
    }

    std::cout << "kimtaesik_noclip_guard listening on 127.0.0.1:" << kPort << "\n";

    while (true) {
        sockaddr_in clientAddr{};
        int clientLen = sizeof(clientAddr);
        SOCKET client = accept(serverSock, reinterpret_cast<sockaddr*>(&clientAddr), &clientLen);
        if (client == INVALID_SOCKET) {
            continue;
        }
        std::thread(handleClient, client).detach();
    }

    closesocket(serverSock);
    WSACleanup();
    return 0;
}
