#include "console_logger.h"

#include "text_formatter.h"

#include <iostream>
#include <stdexcept>
#include <utility>

ConsoleLogger::ConsoleLogger()
    : formatter_(std::make_unique<TextFormatter>()) {
}

void ConsoleLogger::log(const LogEvent& event) {
    if (!formatter_) {
        throw std::logic_error("У ConsoleLogger не установлен форматтер");
    }

    std::cout << formatter_->format(event) << '\n';
}

void ConsoleLogger::setFormatter(std::unique_ptr<ILogFormatter> formatter) {
    if (!formatter) {
        throw std::invalid_argument("Форматтер не может быть пустым");
    }

    formatter_ = std::move(formatter);
}
