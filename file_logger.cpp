#include "file_logger.h"

#include "text_formatter.h"

#include <stdexcept>
#include <utility>

FileLogger::FileLogger(const std::string& filename)
    : file_(filename, std::ios::app),
      formatter_(std::make_unique<TextFormatter>()) {
    // RAII: ресурс захватывается в конструкторе; неудача захвата — ошибка.
    if (!file_.is_open()) {
        throw std::runtime_error(
            "Не удалось открыть файл журнала '" + filename + "' для записи"
        );
    }
}

void FileLogger::log(const LogEvent& event) {
    if (!formatter_) {
        throw std::logic_error("У FileLogger не установлен форматтер");
    }

    if (!file_.is_open()) {
        throw std::runtime_error("Файл журнала закрыт — запись невозможна");
    }

    file_ << formatter_->format(event) << '\n';
    file_.flush();

    if (!file_.good()) {
        throw std::runtime_error("Ошибка записи в файл журнала");
    }
}

void FileLogger::setFormatter(std::unique_ptr<ILogFormatter> formatter) {
    if (!formatter) {
        throw std::invalid_argument("Форматтер не может быть пустым");
    }

    formatter_ = std::move(formatter);
}
