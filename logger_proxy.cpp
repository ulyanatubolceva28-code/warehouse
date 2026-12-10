#include "logger_proxy.h"

#include "console_logger.h"
#include "csv_formatter.h"
#include "file_logger.h"
#include "json_formatter.h"
#include "null_logger.h"
#include "text_formatter.h"

#include <cctype>
#include <sstream>
#include <stdexcept>
#include <utility>

std::unique_ptr<ILogFormatter> createFormatter(const std::string& type) {
    if (type == "text") {
        return std::make_unique<TextFormatter>();
    }

    if (type == "json") {
        return std::make_unique<JsonFormatter>();
    }

    if (type == "csv") {
        return std::make_unique<CsvFormatter>();
    }

    throw std::invalid_argument(
        "Неизвестный формат журнала '" + type +
        "'. Доступны: text, json, csv"
    );
}

std::unique_ptr<ILogger> createLogger(
    const std::string& spec,
    std::string& nameOut
) {
    std::istringstream parts(spec);

    std::string kind;
    parts >> kind;

    if (kind == "console") {
        nameOut = "console";
        return std::make_unique<ConsoleLogger>();
    }

    if (kind == "null") {
        nameOut = "null";
        return std::make_unique<NullLogger>();
    }

    if (kind == "file") {
        std::string filename;
        parts >> filename;

        if (filename.empty()) {
            throw std::invalid_argument(
                "Для файлового логгера нужно имя файла: set_logger file <имя>"
            );
        }

        nameOut = "file '" + filename + "'";
        return std::make_unique<FileLogger>(filename);
    }

    throw std::invalid_argument(
        "Неизвестный тип логгера '" + kind +
        "'. Доступны: console, file <имя>, null"
    );
}

LoggingProxy::LoggingProxy()
    : currentLogger_(std::make_unique<ConsoleLogger>()),
      formatter_(std::make_unique<TextFormatter>()),
      loggerName_("console"),
      formatName_("text") {
}

void LoggingProxy::log(const LogEvent& event) {
    if (currentLogger_) {
        currentLogger_->log(event);
    }
}

void LoggingProxy::setFormatter(std::unique_ptr<ILogFormatter> formatter) {
    if (!formatter) {
        throw std::invalid_argument("Форматтер не может быть пустым");
    }

    formatter_ = std::move(formatter);

    if (currentLogger_) {
        currentLogger_->setFormatter(formatter_->clone());
    }
}

void LoggingProxy::setLogger(
    std::unique_ptr<ILogger> logger,
    const std::string& name
) {
    if (!logger) {
        throw std::invalid_argument("Логгер не может быть пустым");
    }

    // Новый логгер получает клон текущего формата, чтобы смена приёмника
    // не меняла формат записей. Старый логгер закрывается по RAII.
    logger->setFormatter(formatter_->clone());

    currentLogger_ = std::move(logger);
    loggerName_ = name;
}

void LoggingProxy::setLoggerFromString(const std::string& spec) {
    std::string name;
    auto logger = createLogger(spec, name);

    setLogger(std::move(logger), name);
}

void LoggingProxy::setFormatterFromString(const std::string& type) {
    auto formatter = createFormatter(type);

    setFormatter(std::move(formatter));
    formatName_ = type;
}

const std::string& LoggingProxy::currentLoggerName() const noexcept {
    return loggerName_;
}

const std::string& LoggingProxy::currentFormatName() const noexcept {
    return formatName_;
}
