#pragma once

#include "i_log_formatter.h"

// Текстовый формат: [timestamp] [LEVEL] [SOURCE] message
class TextFormatter final : public ILogFormatter {
public:
    std::string format(const LogEvent& event) const override;
    std::unique_ptr<ILogFormatter> clone() const override;
};
