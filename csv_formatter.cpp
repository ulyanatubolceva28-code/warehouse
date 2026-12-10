#include "csv_formatter.h"

#include <sstream>

namespace {

// Разделители и переводы строк внутри полей ломают CSV-строку —
// заменяются пробелами (требование ТЗ к CsvFormatter).
std::string sanitizeCsv(const std::string& value) {
    std::string result = value;

    for (char& ch : result) {
        if (ch == ';' || ch == '\n' || ch == '\r') {
            ch = ' ';
        }
    }

    return result;
}

}

std::string CsvFormatter::format(const LogEvent& event) const {
    std::ostringstream out;

    out << sanitizeCsv(event.timestamp) << ';'
        << sanitizeCsv(event.level) << ';'
        << sanitizeCsv(event.source) << ';'
        << sanitizeCsv(event.message);

    return out.str();
}

std::unique_ptr<ILogFormatter> CsvFormatter::clone() const {
    return std::make_unique<CsvFormatter>(*this);
}
