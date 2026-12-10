#include "input_chain.h"

#include "shop_commands.h"

#include <cctype>
#include <iostream>
#include <sstream>
#include <stdexcept>

// --- Разбор ввода ---

std::vector<std::string> tokenizeInput(const std::string& line) {
    std::vector<std::string> tokens;

    std::size_t index = 0;

    while (index < line.size()) {
        while (index < line.size() && std::isspace(static_cast<unsigned char>(line[index]))) {
            ++index;
        }

        if (index >= line.size()) {
            break;
        }

        if (line[index] == '"') {
            ++index;
            std::string token;

            while (index < line.size() && line[index] != '"') {
                token += line[index];
                ++index;
            }

            if (index >= line.size()) {
                throw std::invalid_argument(
                    "Незакрытая кавычка в строке ввода"
                );
            }

            ++index;  // закрывающая кавычка
            tokens.push_back(std::move(token));
        } else {
            std::string token;

            while (
                index < line.size() &&
                !std::isspace(static_cast<unsigned char>(line[index]))
            ) {
                token += line[index];
                ++index;
            }

            tokens.push_back(std::move(token));
        }
    }

    return tokens;
}

// --- Базовое звено цепочки ---

void InputHandler::setNext(std::shared_ptr<InputHandler> next) {
    next_ = std::move(next);
}

bool InputHandler::handle(const std::vector<std::string>& tokens) {
    if (tryHandle(tokens)) {
        return true;
    }

    if (next_) {
        return next_->handle(tokens);
    }

    return false;
}

std::string InputHandler::lower(const std::string& value) {
    std::string result = value;

    for (char& ch : result) {
        ch = static_cast<char>(
            std::tolower(static_cast<unsigned char>(ch))
        );
    }

    return result;
}

int InputHandler::parseInt(
    const std::string& value,
    const std::string& argumentName
) {
    try {
        std::size_t consumed = 0;
        const int parsed = std::stoi(value, &consumed);

        if (consumed != value.size()) {
            throw std::invalid_argument("");
        }

        return parsed;
    } catch (const std::exception&) {
        throw std::invalid_argument(
            "Неверные аргументы: '" + value + "' не является целым числом (" +
            argumentName + ")"
        );
    }
}

double InputHandler::parseDouble(
    const std::string& value,
    const std::string& argumentName
) {
    try {
        std::size_t consumed = 0;
        const double parsed = std::stod(value, &consumed);

        if (consumed != value.size()) {
            throw std::invalid_argument("");
        }

        return parsed;
    } catch (const std::exception&) {
        throw std::invalid_argument(
            "Неверные аргументы: '" + value + "' не является числом (" +
            argumentName + ")"
        );
    }
}

std::pair<int, int> InputHandler::parseLine(const std::string& value) {
    const std::size_t separator = value.find(':');

    if (separator == std::string::npos || value.find(':', separator + 1) != std::string::npos) {
        throw std::invalid_argument(
            "Неверные аргументы: строка заказа '" + value +
            "' должна иметь вид <ID позиции>:<количество>"
        );
    }

    const int productId = parseInt(value.substr(0, separator), "ID позиции");
    const int quantity = parseInt(value.substr(separator + 1), "количество");

    return {productId, quantity};
}

// --- Обработчик группы товаров ---

namespace {

bool executeCommand(std::unique_ptr<ShopCommand> command) {
    if (!command) {
        return false;
    }

    command->execute();
    return true;
}

[[noreturn]] void throwUsage(const std::string& usage) {
    throw std::invalid_argument("Неверные аргументы. Формат: " + usage);
}

}

bool ProductCommandHandler::tryHandle(const std::vector<std::string>& tokens) {
    if (tokens.empty()) {
        return false;
    }

    const std::string verb = lower(tokens[0]);

    if (verb == "add" && tokens.size() >= 2 && lower(tokens[1]) == "product") {
        if (tokens.size() != 6) {
            throwUsage(
                "add product <Тип> \"<Название>\" <Цена> <Кол-во>"
            );
        }

        auto command = std::make_unique<AddProductCommand>(facade_);
        command->typeName = tokens[2];
        command->name = tokens[3];
        command->price = parseDouble(tokens[4], "цена");
        command->quantity = parseInt(tokens[5], "количество");

        return executeCommand(std::move(command));
    }

    if (verb == "change" && tokens.size() >= 2) {
        const std::string subject = lower(tokens[1]);

        if (subject == "price") {
            if (tokens.size() != 4) {
                throwUsage("change price <ID позиции> <Новая цена>");
            }

            auto command = std::make_unique<ChangePriceCommand>(facade_);
            command->productId = parseInt(tokens[2], "ID позиции");
            command->newPrice = parseDouble(tokens[3], "новая цена");

            return executeCommand(std::move(command));
        }

        if (subject == "quantity") {
            if (tokens.size() != 4) {
                throwUsage("change quantity <ID позиции> <+/-дельта>");
            }

            auto command = std::make_unique<ChangeQuantityCommand>(facade_);
            command->productId = parseInt(tokens[2], "ID позиции");
            command->delta = parseInt(tokens[3], "дельта");

            return executeCommand(std::move(command));
        }

        // change <что-то ещё> — не команда этой группы.
        return false;
    }

    if (verb == "transfer" && tokens.size() >= 2 && lower(tokens[1]) == "product") {
        if (tokens.size() != 5) {
            throwUsage("transfer product <ID позиции> <Откуда> <Куда>");
        }

        auto command = std::make_unique<TransferProductCommand>(facade_);
        command->productId = parseInt(tokens[2], "ID позиции");
        command->fromWarehouse = tokens[3];
        command->toWarehouse = tokens[4];

        return executeCommand(std::move(command));
    }

    if (verb == "remove" && tokens.size() >= 2 && lower(tokens[1]) == "product") {
        if (tokens.size() != 3) {
            throwUsage("remove product <ID позиции>");
        }

        auto command = std::make_unique<RemoveProductCommand>(facade_);
        command->productId = parseInt(tokens[2], "ID позиции");

        return executeCommand(std::move(command));
    }

    // "show products" и синоним из ТЗ работы №4 "show warehouse".
    if (
        verb == "show" && tokens.size() >= 2 &&
        (lower(tokens[1]) == "products" || lower(tokens[1]) == "warehouse")
    ) {
        if (tokens.size() != 2) {
            throwUsage("show products");
        }

        return executeCommand(std::make_unique<ShowProductsCommand>(facade_));
    }

    return false;
}

// --- Обработчик группы заказов ---

bool OrderCommandHandler::tryHandle(const std::vector<std::string>& tokens) {
    if (tokens.empty()) {
        return false;
    }

    const std::string verb = lower(tokens[0]);

    if (verb == "create" && tokens.size() >= 2 && lower(tokens[1]) == "order") {
        // create order "<Клиент>" <Регион> <ID>:<Кол-во> ... <courier|pickup|post>
        if (tokens.size() < 6) {
            if (tokens.size() == 5) {
                // Клиент и регион есть, строк заказа нет — отдельное сообщение.
                throw std::invalid_argument(
                    "Неверные аргументы: не указана строка заказа вида "
                    "<ID позиции>:<количество>. Пример: create order "
                    "\"Покупатель\" Москва 1:2 courier"
                );
            }

            if (tokens.size() == 4) {
                // Только клиент и регион.
                throw std::invalid_argument(
                    "Неверные аргументы: не указаны строки заказа и способ "
                    "доставки. Пример: create order \"Покупатель\" Москва 1:2 courier"
                );
            }

            throwUsage(
                "create order \"<Клиент>\" <Регион> <ID>:<Кол-во> ... <courier|pickup|post>"
            );
        }

        auto command = std::make_unique<CreateOrderCommand>(facade_);
        command->clientId = tokens[2];
        command->region = tokens[3];

        for (std::size_t i = 4; i + 1 < tokens.size(); ++i) {
            command->lines.push_back(parseLine(tokens[i]));
        }

        command->deliveryName = lower(tokens.back());

        return executeCommand(std::move(command));
    }

    if (verb == "confirm" && tokens.size() >= 2) {
        const std::string subject = lower(tokens[1]);

        if (subject == "payment") {
            if (tokens.size() != 3) {
                throwUsage("confirm payment <ID заказа>");
            }

            auto command = std::make_unique<ConfirmPaymentCommand>(facade_);
            command->orderId = parseInt(tokens[2], "ID заказа");

            return executeCommand(std::move(command));
        }

        if (subject == "delivery") {
            if (tokens.size() != 3) {
                throwUsage("confirm delivery <ID заказа>");
            }

            auto command = std::make_unique<ConfirmDeliveryCommand>(facade_);
            command->orderId = parseInt(tokens[2], "ID заказа");

            return executeCommand(std::move(command));
        }

        return false;
    }

    if (verb == "ship" && tokens.size() >= 2 && lower(tokens[1]) == "order") {
        if (tokens.size() != 3) {
            throwUsage("ship order <ID заказа>");
        }

        auto command = std::make_unique<ShipOrderCommand>(facade_);
        command->orderId = parseInt(tokens[2], "ID заказа");

        return executeCommand(std::move(command));
    }

    if (verb == "cancel" && tokens.size() >= 2 && lower(tokens[1]) == "order") {
        if (tokens.size() != 3) {
            throwUsage("cancel order <ID заказа>");
        }

        auto command = std::make_unique<CancelOrderCommand>(facade_);
        command->orderId = parseInt(tokens[2], "ID заказа");

        return executeCommand(std::move(command));
    }

    if (verb == "apply" && tokens.size() >= 2 && lower(tokens[1]) == "promo") {
        if (tokens.size() != 4) {
            throwUsage(
                "apply promo <ID заказа> <percent|cashback|gift|freedelivery>"
            );
        }

        auto command = std::make_unique<ApplyPromoCommand>(facade_);
        command->orderId = parseInt(tokens[2], "ID заказа");
        command->promoName = lower(tokens[3]);

        return executeCommand(std::move(command));
    }

    if (verb == "show" && tokens.size() >= 2) {
        const std::string subject = lower(tokens[1]);

        if (subject == "orders") {
            if (tokens.size() != 2) {
                throwUsage("show orders");
            }

            return executeCommand(std::make_unique<ShowOrdersCommand>(facade_));
        }

        if (subject == "order") {
            if (tokens.size() != 3) {
                throwUsage("show order <ID заказа>");
            }

            auto command = std::make_unique<ShowOrderCommand>(facade_);
            command->orderId = parseInt(tokens[2], "ID заказа");

            return executeCommand(std::move(command));
        }

        return false;
    }

    return false;
}

// --- Обработчик группы журнала (работа №4) ---

bool LoggerCommandHandler::tryHandle(const std::vector<std::string>& tokens) {
    if (tokens.empty()) {
        return false;
    }

    const std::string verb = lower(tokens[0]);

    if (verb == "set_logger") {
        if (tokens.size() < 2) {
            throwUsage("set_logger <console|file <имя>|null>");
        }

        const std::string kind = lower(tokens[1]);

        if (kind != "console" && kind != "file" && kind != "null") {
            throw std::invalid_argument(
                "Неверные аргументы: неизвестный тип логгера '" + tokens[1] +
                "'. Доступны: console, file <имя>, null"
            );
        }

        auto command = std::make_unique<SetLoggerCommand>(facade_);
        command->type = kind;

        if (kind == "file") {
            if (tokens.size() != 3) {
                throwUsage("set_logger file <имя_файла>");
            }

            command->filename = tokens[2];
        } else if (tokens.size() != 2) {
            throwUsage("set_logger <console|null>");
        }

        return executeCommand(std::move(command));
    }

    if (verb == "set_format") {
        if (tokens.size() != 2) {
            throwUsage("set_format <text|json|csv>");
        }

        const std::string kind = lower(tokens[1]);

        if (kind != "text" && kind != "json" && kind != "csv") {
            throw std::invalid_argument(
                "Неверные аргументы: неизвестный формат '" + tokens[1] +
                "'. Доступны: text, json, csv"
            );
        }

        auto command = std::make_unique<SetFormatCommand>(facade_);
        command->type = kind;

        return executeCommand(std::move(command));
    }

    if (
        verb == "show" && tokens.size() == 3 &&
        lower(tokens[1]) == "log" && lower(tokens[2]) == "settings"
    ) {
        return executeCommand(std::make_unique<ShowLogSettingsCommand>(facade_));
    }

    return false;
}

// --- Обработчик сохранения состояния (работа №5) ---

bool SaveShopHandler::tryHandle(const std::vector<std::string>& tokens) {
    if (tokens.empty() || lower(tokens[0]) != "save") {
        return false;
    }

    if (tokens.size() != 2) {
        throwUsage("save <имя_файла>");
    }

    auto command = std::make_unique<SaveShopCommand>(facade_);
    command->filename = tokens[1];

    return executeCommand(std::move(command));
}

// --- Обработчик загрузки состояния (работа №5) ---

bool LoadShopHandler::tryHandle(const std::vector<std::string>& tokens) {
    if (tokens.empty() || lower(tokens[0]) != "load") {
        return false;
    }

    if (tokens.size() != 2) {
        throwUsage("load <имя_файла>");
    }

    auto command = std::make_unique<LoadShopCommand>(facade_);
    command->filename = tokens[1];

    return executeCommand(std::move(command));
}

// --- Информационный обработчик ---

bool InfoCommandHandler::tryHandle(const std::vector<std::string>& tokens) {
    if (tokens.empty()) {
        return false;
    }

    const std::string verb = lower(tokens[0]);

    if (verb == "show" && tokens.size() >= 2) {
        const std::string subject = lower(tokens[1]);

        if (subject == "statistics") {
            if (tokens.size() != 2) {
                throwUsage("show statistics");
            }

            return executeCommand(std::make_unique<ShowStatisticsCommand>(facade_));
        }

        if (subject == "settings") {
            if (tokens.size() != 2) {
                throwUsage("show settings");
            }

            return executeCommand(std::make_unique<ShowSettingsCommand>(facade_));
        }

        return false;
    }

    if (verb == "help") {
        if (tokens.size() != 1) {
            throwUsage("help");
        }

        return executeCommand(std::make_unique<HelpCommand>(facade_));
    }

    if (verb == "demo" && tokens.size() >= 2) {
        const std::string subject = lower(tokens[1]);

        if (subject != "lab1" && subject != "lab2") {
            throwUsage("demo <lab1|lab2>");
        }

        auto command = std::make_unique<DemoCommand>();
        command->labNumber = (subject == "lab1") ? 1 : 2;

        return executeCommand(std::move(command));
    }

    return false;
}

// --- Терминальное звено ---

bool UnknownCommandHandler::tryHandle(const std::vector<std::string>& tokens) {
    std::string unknown;

    for (const std::string& token : tokens) {
        if (!unknown.empty()) {
            unknown += ' ';
        }

        unknown += token;
    }

    std::cout
        << "Неизвестная команда: " << unknown
        << "\nВведите help, чтобы посмотреть грамматику команд.\n";

    return true;
}
