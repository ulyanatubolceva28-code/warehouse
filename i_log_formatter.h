#pragma once

#include "log_event.h"

#include <memory>
#include <string>

// Паттерн «Адаптер» (работа №4): единый интерфейс преобразования события
// в строку выбранного формата. Конкретные адаптеры — TextFormatter,
// JsonFormatter, CsvFormatter.
class ILogFormatter {
public:
    virtual ~ILogFormatter() = default;

    virtual std::string format(const LogEvent& event) const = 0;

    // Копия адаптера: прокси хранит текущий формат и переносит его
    // в сменный логгер (уникальные указатели не копируются).
    virtual std::unique_ptr<ILogFormatter> clone() const = 0;
};
