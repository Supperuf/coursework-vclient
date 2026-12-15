#ifndef VECTORLOADER_H
#define VECTORLOADER_H
#include <string>
#include <vector>
/** @file VectorLoader.h
 * @brief Чтение исходных числовых векторов.
 */
/** @brief Загружает векторы из текстового файла и проверяет его формат. */
class VectorLoader {
public:
    /** @brief Читает число векторов и значения каждого вектора.
     * @param filename Путь к файлу исходных данных.
     * @return Векторы в порядке следования в файле.
     * @throw std::runtime_error При недоступности файла или нарушении формата.
     */
    static std::vector<std::vector<double>> load(const std::string& filename);
};
#endif
