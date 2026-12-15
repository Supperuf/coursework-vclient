/** @file VectorLoader.cpp
 * @brief Чтение и проверка входных числовых векторов.
 */
#include "VectorLoader.h"
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <cstdint>
#include <charconv>
#include <cmath>
#include <utility>

/** @brief Читает неотрицательное целое число в пределах uint32_t.
 * @param line Поток текущей строки. @param context Место ошибки.
 * @return Считанное число. @throw std::runtime_error При неверном формате.
 */
static uint32_t readCount(std::istringstream& line, const std::string& context) {
    std::string token;
    uint32_t n = 0;
    if (!(line >> token)) throw std::runtime_error(context + ": отсутствует целое число");
    auto r = std::from_chars(token.data(), token.data() + token.size(), n);
    if (r.ec != std::errc{} || r.ptr != token.data() + token.size())
        throw std::runtime_error(context + ": неверное беззнаковое целое число '" + token + "'");
    return n;
}

std::vector<std::vector<double>> VectorLoader::load(const std::string& filename) {
    std::ifstream file(filename);
    std::string context = "VectorLoader::load: файл " + filename;
    if (!file) throw std::runtime_error(context + ": не удалось открыть файл");
    std::string line, extra;
    if (!std::getline(file, line)) throw std::runtime_error(context + ": отсутствует число векторов");
    std::istringstream first(line);
    uint32_t count = readCount(first, context + ", строка 1");
    if (first >> extra) throw std::runtime_error(context + ": лишние данные в первой строке");
    std::vector<std::vector<double>> vectors;
    for (uint32_t i = 0; i < count; ++i) {
        std::string row = context + ", вектор " + std::to_string(static_cast<uint64_t>(i) + 1);
        if (!std::getline(file, line)) throw std::runtime_error(row + ": отсутствует строка");
        std::istringstream in(line);
        uint32_t size = readCount(in, row);
        std::vector<double> vec;
        for (uint32_t j = 0; j < size; ++j) {
            double value;
            if (!(in >> value) || !std::isfinite(value))
                throw std::runtime_error(row + ": неверный элемент " + std::to_string(static_cast<uint64_t>(j) + 1));
            vec.push_back(value);
        }
        if (in >> extra) throw std::runtime_error(row + ": лишние элементы");
        vectors.push_back(std::move(vec));
    }
    while (std::getline(file, line)) {
        std::istringstream tail(line);
        if (tail >> extra) throw std::runtime_error(context + ": лишние строки после векторов");
    }
    if (file.bad()) throw std::runtime_error(context + ": ошибка чтения");
    return vectors;
}
