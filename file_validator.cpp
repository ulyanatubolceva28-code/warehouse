#include "file_validator.h"

#include <array>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace {

// Таблица CRC32 (полином 0xEDB88320, отражённый), строится один раз.
std::array<std::uint32_t, 256> buildCrcTable() {
    std::array<std::uint32_t, 256> table{};

    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t value = i;

        for (int bit = 0; bit < 8; ++bit) {
            value = (value & 1u) ? (0xEDB88320u ^ (value >> 1)) : (value >> 1);
        }

        table[i] = value;
    }

    return table;
}

const std::array<std::uint32_t, 256>& crcTable() {
    static const std::array<std::uint32_t, 256> table = buildCrcTable();

    return table;
}

std::string readLine(std::istream& in, const char* what) {
    std::string line;

    if (!std::getline(in, line)) {
        throw std::runtime_error(
            std::string("Файл сохранения повреждён: не найдена строка ") + what
        );
    }

    while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) {
        line.pop_back();
    }

    return line;
}

}

std::uint32_t FileValidator::crc32(const std::string& data) {
    const auto& table = crcTable();
    std::uint32_t crc = 0xFFFFFFFFu;

    for (const unsigned char byte : data) {
        crc = table[(crc ^ byte) & 0xFFu] ^ (crc >> 8);
    }

    return crc ^ 0xFFFFFFFFu;
}

bool FileValidator::validateSignature(std::istream& in) {
    return readLine(in, "сигнатуры") == SIGNATURE;
}

bool FileValidator::validateVersion(std::istream& in, int& versionOut) {
    const std::string line = readLine(in, "версии формата");

    const std::string prefix = "FORMAT_VERSION ";

    if (line.rfind(prefix, 0) != 0) {
        return false;
    }

    std::istringstream parts(line.substr(prefix.size()));

    int version = 0;

    if (!(parts >> version) || version <= 0) {
        return false;
    }

    versionOut = version;

    return true;
}

std::uint32_t FileValidator::declaredChecksum(std::istream& in) {
    const std::string line = readLine(in, "контрольной суммы");

    const std::string prefix = "CHECKSUM crc32:";

    if (line.rfind(prefix, 0) != 0) {
        throw std::runtime_error("Файл сохранения повреждён: нет контрольной суммы");
    }

    const std::string hex = line.substr(prefix.size());

    if (hex.size() != 8) {
        throw std::runtime_error("Файл сохранения повреждён: неверная запись контрольной суммы");
    }

    std::uint32_t value = 0;

    std::istringstream parts(hex);
    parts >> std::hex >> value;

    if (parts.fail()) {
        throw std::runtime_error("Файл сохранения повреждён: неверная запись контрольной суммы");
    }

    return value;
}

bool FileValidator::validateChecksum(std::istream& in, const std::string& body) {
    return declaredChecksum(in) == crc32(body);
}

bool FileValidator::validate(const std::string& filename) {
    // RAII: поток закрыт деструктором при любом выходе из метода.
    std::ifstream in(filename);

    if (!in.is_open()) {
        return false;
    }

    int version = 0;

    if (!validateSignature(in) || !validateVersion(in, version)) {
        return false;
    }

    if (version != CURRENT_VERSION) {
        return false;
    }

    const std::uint32_t declared = declaredChecksum(in);

    // Тело — всё, что после строки CHECKSUM, до конца файла.
    std::ostringstream rest;
    rest << in.rdbuf();

    return crc32(rest.str()) == declared;
}
