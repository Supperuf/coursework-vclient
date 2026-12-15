#ifndef SHA1AUTH_H
#define SHA1AUTH_H
#include <string>
/** @file Sha1Auth.h
 * @brief Вычисление хэша для аутентификации.
 */
/** @brief Реализует вычисление SHA-1 от соли и пароля. */
class Sha1Auth {
public:
    /** @brief Вычисляет SHA-1 от конкатенации SALT16 и PASSWORD.
     * @param salt Соль сервера (16 шестнадцатеричных цифр).
     * @param password Пароль клиента.
     * @return 40 шестнадцатеричных цифр в верхнем регистре.
     */
    static std::string computeSHA1(const std::string& salt, const std::string& password);
};
#endif
