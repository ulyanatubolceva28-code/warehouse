#include "shop_loader.h"

#include "file_validator.h"

#include <fstream>
#include <sstream>
#include <stdexcept>

ShopMemento ShopLoader::load(const std::string& filename) const {
    // RAII: ifstream закрыт деструктором при любом выходе.
    std::ifstream in(filename);

    if (!in.is_open()) {
        throw std::runtime_error(
            "Не удалось открыть файл сохранения '" + filename + "'"
        );
    }

    // 1. Сигнатура файла.
    if (!FileValidator::validateSignature(in)) {
        throw std::runtime_error(
            "Ошибка валидации '" + filename + "': неверная сигнатура файла"
        );
    }

    // 2. Версия формата.
    int version = 0;

    if (!FileValidator::validateVersion(in, version)) {
        throw std::runtime_error(
            "Ошибка валидации '" + filename + "': неверная строка версии формата"
        );
    }

    if (version != FileValidator::CURRENT_VERSION) {
        throw std::runtime_error(
            "Ошибка валидации '" + filename + "': версия формата " +
            std::to_string(version) + " не поддерживается (ожидалась " +
            std::to_string(FileValidator::CURRENT_VERSION) + ")"
        );
    }

    // Пропускаем строку CHECKSUM из потока: сама сверка выполняется
    // ниже отдельным чтением заголовка (validateChecksum).
    std::string checksumLine;
    std::getline(in, checksumLine);

    // 3. Тело файла (после строки CHECKSUM — до конца файла).
    std::ostringstream bodyStream;
    bodyStream << in.rdbuf();

    const std::string body = bodyStream.str();

    // 4. Контрольная сумма тела против записанной в заголовке.
    std::ifstream headerCheck(filename);

    if (!headerCheck.is_open()) {
        throw std::runtime_error(
            "Не удалось повторно открыть '" + filename + "' для проверки"
        );
    }

    std::string signatureLine;
    std::string versionLine;

    std::getline(headerCheck, signatureLine);
    std::getline(headerCheck, versionLine);

    if (!FileValidator::validateChecksum(headerCheck, body)) {
        throw std::runtime_error(
            "Ошибка валидации '" + filename +
            "': не совпала контрольная сумма (файл повреждён)"
        );
    }

    // 5. Разбор тела в снимок с проверкой структуры.
    return ShopMemento::deserializeBody(body);
}
