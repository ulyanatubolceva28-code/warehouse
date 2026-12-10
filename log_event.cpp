#include "log_event.h"

#include <chrono>
#include <ctime>

namespace {

std::string pad2(int value) {
    const std::string raw = std::to_string(value);

    return raw.size() < 2 ? "0" + raw : raw;
}

}

std::string toString(LogLevel level) {
    switch (level) {
        case LogLevel::Info:
            return "INFO";
        case LogLevel::Warning:
            return "WARNING";
        case LogLevel::Error:
            return "ERROR";
        case LogLevel::Alert:
            return "ALERT";
    }

    return "INFO";
}

LogEvent::LogEvent(
    std::string eventTimestamp,
    LogLevel eventLevel,
    std::string eventSource,
    std::string eventMessage
)
    : timestamp(std::move(eventTimestamp)),
      level(toString(eventLevel)),
      source(std::move(eventSource)),
      message(std::move(eventMessage)) {
}

std::string LogEvent::currentTimestamp() {
    const std::time_t now = std::chrono::system_clock::to_time_t(
        std::chrono::system_clock::now()
    );

    std::tm localParts{};

    localtime_r(&now, &localParts);

    return pad2(localParts.tm_year + 1900) + "-" +
           pad2(localParts.tm_mon + 1) + "-" +
           pad2(localParts.tm_mday) + " " +
           pad2(localParts.tm_hour) + ":" +
           pad2(localParts.tm_min) + ":" +
           pad2(localParts.tm_sec);
}
