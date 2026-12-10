#include "null_logger.h"

void NullLogger::log(const LogEvent&) {
    // Пустая реализация: отключённый журнал.
}

void NullLogger::setFormatter(std::unique_ptr<ILogFormatter>) {
    // Форматтер при отключённом журнале не нужен.
}
