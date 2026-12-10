#pragma once

#include "i_log_formatter.h"

// JSON-формат: {"timestamp": "...", "level": "...", "source": "...", "message": "..."}
// Специальные символы в source и message экранируются.
class JsonFormatter final : public ILogFormatter {
public:
    std::string format(const LogEvent& event) const override;
    std::unique_ptr<ILogFormatter> clone() const override;
};
