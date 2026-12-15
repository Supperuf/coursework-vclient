#ifndef NETWORKSERVICE_H
#define NETWORKSERVICE_H
#include <cstddef>
#include <string>
#include <vector>

/** @file NetworkService.h
 * @brief TCP-обмен с сервером обработки векторов.
 */
/** @brief Управляет TCP-соединением и обменом по протоколу клиента.
 * @details Передает текстовые сообщения аутентификации и двоичные векторы.
 */
class NetworkService {
    int sock; ///< Дескриптор сокета; -1 означает отсутствие соединения.
    std::string endpoint; ///< Адрес и порт для диагностики ошибок.
    /** @brief Отправляет ровно size байт.
     * @param data Буфер данных. @param size Размер буфера в байтах.
     * @throw std::runtime_error При ошибке отправки.
     */
    void sendAll(const void* data, std::size_t size);
    /** @brief Принимает ровно size байт.
     * @param data Буфер для приема. @param size Число байт.
     * @throw std::runtime_error При ошибке или преждевременном разрыве соединения.
     */
    void receiveAll(void* data, std::size_t size);
public:
    /** @brief Создает объект без установленного соединения. */
    NetworkService();
    /** @brief Закрывает сокет при уничтожении объекта. */
    ~NetworkService();
    NetworkService(const NetworkService&) = delete;
    NetworkService& operator=(const NetworkService&) = delete;
    /** @brief Устанавливает TCP-соединение.
     * @param ip IPv4-адрес сервера. @param port Порт сервера (1–65535).
     * @throw std::runtime_error При недопустимом адресе или ошибке соединения.
     */
    void openConnection(const std::string& ip, int port);
    /** @brief Закрывает текущее соединение. */
    void closeSocket();
    /** @brief Передает текстовое сообщение без завершающего нуля или перевода строки.
     * @param data Текст сообщения. @throw std::runtime_error При ошибке отправки.
     */
    void sendText(const std::string& data);
    /** @brief Принимает 16-символьную соль или ERR.
     * @return Строка соли. @throw std::runtime_error При отказе или неверном формате.
     */
    std::string receiveSalt();
    /** @brief Проверяет ответ сервера OK или ERR.
     * @throw std::runtime_error Если доступ не разрешен или ответ неверен.
     */
    void checkAuthResult();
    /** @brief Отправляет каждый вектор и принимает его результат перед следующим вектором.
     * @param vectors Исходные векторы. @return Результаты в порядке входных векторов.
     * @throw std::runtime_error При нарушении протокола или ошибке обмена.
     */
    std::vector<double> exchangeVectors(const std::vector<std::vector<double>>& vectors);
};
#endif
