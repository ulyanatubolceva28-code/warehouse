#include "json_formatter.h"

#include <sstream>

namespace {

std::string escapeJson(const std::string& value) {
    std::ostringstream out;

    for (const char ch : value) {
        switch (ch) {
            case '"':
                out << "\\\"";
                break;
            case '\\':
                out << "\\\\";
                break;
            case '\n':
                out << "\\n";
                break;
            case '\r':
                out << "\\r";
                break;
            case '\t':
                out << "\\t";
                break;
            default:
                if (static_cast<unsigned char>(ch) < 0x20) {
                    // Непечатаемые символы — универсальная escape-последовательность.
                    static const char hex[] = "0123456789abcdef";
                    out << "\\u00" << hex[(ch >> 4) & 0xF] << hex[ch & 0xF];
                } else {
                    out << ch;
                }
        }
    }

    return out.str();
}

}

std::string JsonFormatter::format(const LogEvent& event) const {
    // JSON ISO-8601: между датой и временем «T».
    std::string isoTimestamp = event.timestamp;

    const std::size_t separator = isoTimestamp.find(' ');

    if (separator != std::string::npos) {
        isoTimestamp[separator] = 'T';
    }

    std::ostringstream out;

    out << "{\"timestamp\": \"" << escapeJson(isoTimestamp)
        << "\", \"level\": \"" << escapeJson(event.level)
        << "\", \"source\": \"" << escapeJson(event.source)
        << "\", \"message\": \"" << escapeJson(event.message)
        << "\"}";

    return out.str();
}

std::unique_ptr<ILogFormatter> JsonFormatter::clone() const {
    return std::make_unique<JsonFormatter>(*this);
}
