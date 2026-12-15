/** @file NetworkService.cpp
 * @brief Реализация TCP-обмена.
 */
#include "NetworkService.h"
#include <sys/socket.h>
#include <sys/time.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
#include <cstdint>
#include <limits>
#include <stdexcept>

NetworkService::NetworkService() : sock(-1) {}
NetworkService::~NetworkService() { closeSocket(); }

void NetworkService::openConnection(const std::string& ip, int port) {
    closeSocket();
    endpoint = ip + ":" + std::to_string(port);
    if (port < 1 || port > 65535)
        throw std::runtime_error("NetworkService::openConnection: недопустимый порт " + endpoint);
    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(static_cast<uint16_t>(port));
    if (inet_pton(AF_INET, ip.c_str(), &server_addr.sin_addr) != 1)
        throw std::runtime_error("NetworkService::openConnection: неверный IPv4-адрес " + endpoint);
    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0)
        throw std::runtime_error("NetworkService::openConnection: socket: " + endpoint + ": " + std::strerror(errno));
    timeval timeout{30, 0};
    if (setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) < 0 ||
        setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)) < 0)
        throw std::runtime_error("NetworkService::openConnection: ошибка установки тайм-аута: " + endpoint + ": " + std::strerror(errno));
    if (connect(sock, reinterpret_cast<sockaddr*>(&server_addr), sizeof(server_addr)) < 0)
        throw std::runtime_error("NetworkService::openConnection: ошибка подключения к " + endpoint + ": " + std::strerror(errno));
}

void NetworkService::closeSocket() {
    if (sock >= 0) { close(sock); sock = -1; }
}

void NetworkService::sendAll(const void* data, std::size_t size) {
    const auto* p = static_cast<const char*>(data);
    while (size) {
        ssize_t n = send(sock, p, size, MSG_NOSIGNAL);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) throw std::runtime_error("NetworkService::sendAll: ошибка отправки: " + endpoint + ": " + (n == 0 ? "соединение закрыто" : std::strerror(errno)));
        p += n; size -= static_cast<std::size_t>(n);
    }
}

void NetworkService::receiveAll(void* data, std::size_t size) {
    auto* p = static_cast<char*>(data);
    while (size) {
        ssize_t n = recv(sock, p, size, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) throw std::runtime_error("NetworkService::receiveAll: ошибка приема: " + endpoint + ": " + (n == 0 ? "соединение закрыто" : std::strerror(errno)));
        p += n; size -= static_cast<std::size_t>(n);
    }
}

void NetworkService::sendText(const std::string& data) {
    sendAll(data.data(), data.size());
}

std::string NetworkService::receiveSalt() {
    std::string salt(3, '\0');
    receiveAll(salt.data(), salt.size());
    if (salt == "ERR") throw std::runtime_error("NetworkService::receiveSalt: ошибка идентификации: сервер вернул ERR");
    salt.resize(16);
    receiveAll(salt.data() + 3, 13);
    if (salt.find_first_not_of("0123456789ABCDEF") != std::string::npos)
        throw std::runtime_error("NetworkService::receiveSalt: неверный формат SALT16");
    return salt;
}

void NetworkService::checkAuthResult() {
    char first;
    receiveAll(&first, 1);
    if (first == 'O') {
        char second;
        receiveAll(&second, 1);
        if (second == 'K') return;
    } else if (first == 'E') {
        char tail[2];
        receiveAll(tail, sizeof(tail));
        if (tail[0] == 'R' && tail[1] == 'R')
            throw std::runtime_error("NetworkService::checkAuthResult: ошибка аутентификации: сервер вернул ERR");
    }
    throw std::runtime_error("NetworkService::checkAuthResult: неверный ответ сервера");
}

std::vector<double> NetworkService::exchangeVectors(const std::vector<std::vector<double>>& vectors) {
    static_assert(sizeof(double) == 8, "Protocol requires 64-bit double");
    if (vectors.size() > std::numeric_limits<uint32_t>::max())
        throw std::runtime_error("NetworkService::exchangeVectors: слишком много векторов");
    uint32_t count = static_cast<uint32_t>(vectors.size());
    sendAll(&count, sizeof(count));
    std::vector<double> results;
    results.reserve(vectors.size());
    for (const auto& vec : vectors) {
        if (vec.size() > std::numeric_limits<uint32_t>::max())
            throw std::runtime_error("NetworkService::exchangeVectors: слишком большой вектор");
        uint32_t size = static_cast<uint32_t>(vec.size());
        sendAll(&size, sizeof(size));
        sendAll(vec.data(), vec.size() * sizeof(double));
        double result;
        receiveAll(&result, sizeof(result));
        results.push_back(result);
    }
    return results;
}
