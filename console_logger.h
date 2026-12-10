#pragma once

#include "i_logger.h"

// Логгер в консоль: форматирует событие и пишет в стандартный вывод.
class ConsoleLogger final : public ILogger {
public:
    ConsoleLogger();

    void log(const LogEvent& event) override;
    void setFormatter(std::unique_ptr<ILogFormatter> formatter) override;

private:
    std::unique_ptr<ILogFormatter> formatter_;
};
