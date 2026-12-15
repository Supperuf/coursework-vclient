#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <stdexcept>
#include <charconv>
#include <cstdlib>
#include <limits>
#include <iomanip>
#include <utility>
#include <iterator>
#include "VectorLoader.h"
#include "NetworkService.h"
#include "Sha1Auth.h"

/** @file main.cpp
 * @brief Командная строка, конфигурация, запуск клиента и запись результатов.
 */
/** @brief Выводит справку по командной строке. */
void printHelp() {
    std::cout << "Использование: vclient -a <IP> [-p <PORT>] -i <input.txt> -o <output.txt> [-c <config>]\n"
              << "  -a  IPv4-адрес сервера (обязательный)\n"
              << "  -p  порт (по умолчанию 33333)\n"
              << "  -i  файл исходных векторов (обязательный)\n"
              << "  -o  файл результатов (обязательный)\n"
              << "  -c  файл логина и пароля (по умолчанию ~/.config/vclient.conf)\n"
              << "  -h  справка\n";
}

/** @brief Возвращает путь к конфигурации по умолчанию.
 * @return Путь в домашнем каталоге. @throw std::runtime_error Если HOME не задан.
 */
static std::string defaultConfig() {
    const char* home = std::getenv("HOME");
    if (!home || !*home) throw std::runtime_error("defaultConfig: переменная HOME не задана");
    return std::string(home) + "/.config/vclient.conf";
}

/** @brief Считывает логин и пароль клиента.
 * @param path Путь к конфигурации.
 * @return Пара логин, пароль. @throw std::runtime_error При ошибке файла или формата.
 * @details Допустим формат login:password или два разделенных пробелом/строками поля.
 */
static std::pair<std::string,std::string> loadCredentials(const std::string& path) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("loadCredentials: не удалось открыть конфигурационный файл " + path);
    std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    auto trim = [](const std::string& value) {
        auto first = value.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) return std::string{};
        return value.substr(first, value.find_last_not_of(" \t\r\n") - first + 1);
    };
    text = trim(text);
    std::string login, password, extra;
    auto pos = text.find(':');
    if (pos != std::string::npos) {
        login = trim(text.substr(0, pos));
        password = trim(text.substr(pos + 1));
    } else {
        std::istringstream in(text);
        if (!(in >> login >> password) || (in >> extra))
            throw std::runtime_error("loadCredentials: неверный формат файла " + path);
    }
    if (login.empty() || password.empty() || login.find_first_of(" \t\r\n") != std::string::npos || password.find_first_of("\r\n") != std::string::npos)
        throw std::runtime_error("loadCredentials: неверный формат логина или пароля в файле " + path);
    return {login, password};
}

/** @brief Сохраняет результаты в одну строку: количество и числа double.
 * @param path Путь к выходному файлу. @param results Результаты вычислений.
 * @throw std::runtime_error При ошибке открытия или записи.
 */
static void saveResults(const std::string& path, const std::vector<double>& results) {
    std::ofstream out(path);
    if (!out) throw std::runtime_error("saveResults: не удалось открыть файл " + path);
    out << results.size() << std::setprecision(std::numeric_limits<double>::max_digits10);
    for (double value : results) out << ' ' << value;
    out << '\n';
    out.close();
    if (!out) throw std::runtime_error("saveResults: ошибка записи файла " + path);
}

/** @brief Основная функция программы.
 * @param argc Количество аргументов. @param argv Аргументы командной строки.
 * @return 0 при успехе, 1 при ошибке.
 */
int main(int argc, char** argv) {
    if (argc == 1 || (argc == 2 && (std::string(argv[1]) == "-h" || std::string(argv[1]) == "--help"))) {
        printHelp(); return 0;
    }
    try {
        std::string address, inFile, outFile, configFile;
        int port = 33333;
        for (int i = 1; i < argc; ++i) {
            std::string opt = argv[i];
            if (opt != "-a" && opt != "-p" && opt != "-i" && opt != "-o" && opt != "-c")
                throw std::runtime_error("main: неизвестный или недопустимый совместно параметр " + opt);
            if (i + 1 == argc || std::string(argv[i+1]).rfind("-", 0) == 0)
                throw std::runtime_error("main: отсутствует значение параметра " + opt);
            std::string value = argv[++i];
            if (opt == "-a") address = value;
            else if (opt == "-i") inFile = value;
            else if (opt == "-o") outFile = value;
            else if (opt == "-c") configFile = value;
            else {
                auto r = std::from_chars(value.data(), value.data()+value.size(), port);
                if (r.ec != std::errc{} || r.ptr != value.data()+value.size() || port < 1 || port > 65535)
                    throw std::runtime_error("main: неверный порт -p " + value);
            }
        }
        if (address.empty() || inFile.empty() || outFile.empty())
            throw std::runtime_error("main: обязательные параметры -a, -i, -o должны быть указаны");
        auto vectors = VectorLoader::load(inFile);
        if (configFile.empty()) configFile = defaultConfig();
        auto credentials = loadCredentials(configFile);
        NetworkService net;
        net.openConnection(address, port);
        net.sendText(credentials.first);
        std::string salt = net.receiveSalt();
        net.sendText(Sha1Auth::computeSHA1(salt, credentials.second));
        net.checkAuthResult();
        auto results = net.exchangeVectors(vectors);
        net.closeSocket();
        saveResults(outFile, results);
        std::cout << "Успешно завершено.\n";
    } catch (const std::exception& e) {
        std::cerr << "Критическая ошибка: " << e.what() << '\n';
        return 1;
    }
    return 0;
}
