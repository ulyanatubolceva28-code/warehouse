#pragma once

#include <cstdint>
#include <iosfwd>
#include <string>

// Валидация файла сохранения (работа №5).
// Формат файла зафиксирован:
//   строка 1: сигнатура "SHOP_SAVE_V1"
//   строка 2: "FORMAT_VERSION <число>"
//   строка 3: "CHECKSUM crc32:<8 шестнадцатеричных цифр>"
//   далее — тело сохранения (весь остальной текст файла).
// Контрольная сумма — детерминированный CRC32 (полином 0xEDB88320)
// по байтам тела; алгоритм зафиксирован в формате сохранения.
class FileValidator {
public:
    static constexpr const char* SIGNATURE = "SHOP_SAVE_V1";
    static constexpr int CURRENT_VERSION = 1;

    // Полная проверка файла перед загрузкой: сигнатура, версия,
    // контрольная сумма тела. false — файл повреждён (подробность —
    // в исключениях ShopLoader).
    static bool validate(const std::string& filename);

    // Проверка первой строки файла (сигнатура SHOP_SAVE_V1).
    static bool validateSignature(std::istream& in);

    // Проверка номера версии формата (читает строку FORMAT_VERSION).
    static bool validateVersion(std::istream& in, int& versionOut);

    // Сверка контрольной суммы из файла с вычисленной по телу.
    static bool validateChecksum(std::istream& in, const std::string& body);

    // Детерминированный CRC32 по байтам строки.
    static std::uint32_t crc32(const std::string& data);

    // Чтение заголовка: записанная в файле контрольная сумма тела.
    static std::uint32_t declaredChecksum(std::istream& in);
};
