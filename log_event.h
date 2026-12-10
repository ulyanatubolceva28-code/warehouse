#pragma once

#include <string>

// Уровни важности события (ТЗ работы №4).
enum class LogLevel {
    Info,
    Warning,
    Error,
    Alert
};

std::string toString(LogLevel level);

// Событие журнала: единая структура для всех источников и форматов.
// Форматтеры (Adapter) преобразуют её в строку нужного вида.
struct LogEvent {
    std::string timestamp;  // «YYYY-MM-DD HH:MM:SS» (ISO, пробел как разделитель)
    std::string level;      // "INFO" / "WARNING" / "ERROR" / "ALERT"
    std::string source;     // "USER" / "ORDER" / "PRICE" / "WAREHOUSE" / ...
    std::string message;

    LogEvent(std::string eventTimestamp, LogLevel eventLevel, std::string source, std::string message);

    // Текущее время в формате ISO с точностью до секунды.
    static std::string currentTimestamp();
};
