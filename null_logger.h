#pragma once

#include "i_logger.h"

// «Нулевой» логгер: отключение журналирования. Все вызовы пустые.
class NullLogger final : public ILogger {
public:
    void log(const LogEvent& event) override;
    void setFormatter(std::unique_ptr<ILogFormatter> formatter) override;
};
