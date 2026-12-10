#pragma once

#include "i_log_formatter.h"

// CSV-формат: timestamp;LEVEL;SOURCE;message
// Символы «;» и переводы строк внутри полей заменяются пробелами.
class CsvFormatter final : public ILogFormatter {
public:
    std::string format(const LogEvent& event) const override;
    std::unique_ptr<ILogFormatter> clone() const override;
};
