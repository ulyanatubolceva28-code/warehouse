#pragma once

#include "i_logger.h"

#include <fstream>
#include <string>

// Файловый логгер с RAII: файл открывается в конструкторе (с проверкой
// открытия) и гарантированно закрывается в деструкторе — при любом
// выходе из области видимости, включая исключения.
// Копирование запрещено (владение открытым файлом уникально).
class FileLogger final : public ILogger {
public:
    explicit FileLogger(const std::string& filename);

    FileLogger(const FileLogger&) = delete;
    FileLogger& operator=(const FileLogger&) = delete;

    void log(const LogEvent& event) override;
    void setFormatter(std::unique_ptr<ILogFormatter> formatter) override;

private:
    std::ofstream file_;
    std::unique_ptr<ILogFormatter> formatter_;
};
