#pragma once

#include "i_logger.h"

#include <memory>
#include <string>

// Паттерн «Прокси» (работа №4): реализует тот же интерфейс ILogger,
// что и логгеры, и делегирует вызовы текущему логгеру.
// Позволяет менять логгер (console/file/null) и формат (text/json/csv)
// в рантайме без изменения клиентского кода.
class LoggingProxy final : public ILogger {
public:
    LoggingProxy();

    // Форматирование происходит ровно один раз — в текущем логгере.
    void log(const LogEvent& event) override;

    // Смена формата: прокси хранит текущий адаптер и синхронизирует
    // его с текущим логгером (клоном, т.к. unique_ptr не копируется).
    void setFormatter(std::unique_ptr<ILogFormatter> formatter) override;

    // Смена логгера в рантайме: старый логгер (например, файловый)
    // закрывается по RAII при разрушении unique_ptr.
    void setLogger(std::unique_ptr<ILogger> logger, const std::string& name);

    // Варианты для пользовательских команд:
    //   spec: "console" | "null" | "file <имя_файла>"
    //   type: "text" | "json" | "csv"
    void setLoggerFromString(const std::string& spec);
    void setFormatterFromString(const std::string& type);

    const std::string& currentLoggerName() const noexcept;
    const std::string& currentFormatName() const noexcept;

private:
    std::unique_ptr<ILogger> currentLogger_;
    std::unique_ptr<ILogFormatter> formatter_;
    std::string loggerName_;
    std::string formatName_;
};

// Фабрика адаптеров: создаёт форматтер по строковому идентификатору.
std::unique_ptr<ILogFormatter> createFormatter(const std::string& type);

// Фабрика логгеров: spec = "console" | "null" | "file <имя>".
// Возвращает логгер и его человекочитаемое имя.
std::unique_ptr<ILogger> createLogger(
    const std::string& spec,
    std::string& nameOut
);
