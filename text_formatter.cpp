#include "text_formatter.h"

#include <sstream>

std::string TextFormatter::format(const LogEvent& event) const {
    std::ostringstream out;

    out << '[' << event.timestamp << "] ["
        << event.level << "] ["
        << event.source << "] "
        << event.message;

    return out.str();
}

std::unique_ptr<ILogFormatter> TextFormatter::clone() const {
    return std::make_unique<TextFormatter>(*this);
}
