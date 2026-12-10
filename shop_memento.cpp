#include "shop_memento.h"

#include <iomanip>
#include <sstream>
#include <stdexcept>

std::string encodeToken(const std::string& value) {
    // Строковые поля с пробелами кодируются, чтобы запись оставалась
    // «одна строка файла — одна запись» и разбиралась однозначно.
    std::string out;

    for (const char ch : value) {
        switch (ch) {
            case '\\':
                out += "\\\\";
                break;
            case ' ':
                out += "\\s";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\r':
                out += "\\r";
                break;
            case '\t':
                out += "\\t";
                break;
            default:
                out += ch;
        }
    }

    return out;
}

std::string decodeToken(const std::string& value) {
    std::string out;

    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '\\' && i + 1 < value.size()) {
            const char next = value[++i];

            switch (next) {
                case '\\':
                    out += '\\';
                    break;
                case 's':
                    out += ' ';
                    break;
                case 'n':
                    out += '\n';
                    break;
                case 'r':
                    out += '\r';
                    break;
                case 't':
                    out += '\t';
                    break;
                default:
                    out += '\\';
                    out += next;
            }
        } else {
            out += value[i];
        }
    }

    return out;
}

namespace {

std::string number(double value) {
    std::ostringstream out;
    out << std::setprecision(12) << value;

    return out.str();
}

std::vector<std::string> splitTokens(const std::string& line) {
    std::vector<std::string> tokens;

    std::istringstream parts(line);
    std::string token;

    while (parts >> token) {
        tokens.push_back(token);
    }

    return tokens;
}

int parseInt(const std::string& token, const char* what) {
    try {
        std::size_t consumed = 0;
        const int value = std::stoi(token, &consumed);

        if (consumed != token.size()) {
            throw std::invalid_argument("лишние символы");
        }

        return value;
    } catch (const std::exception&) {
        throw std::runtime_error(
            std::string("Файл сохранения повреждён: ожидалось число (") +
            what + ")"
        );
    }
}

double parseDouble(const std::string& token, const char* what) {
    try {
        std::size_t consumed = 0;
        const double value = std::stod(token, &consumed);

        if (consumed != token.size()) {
            throw std::invalid_argument("лишние символы");
        }

        return value;
    } catch (const std::exception&) {
        throw std::runtime_error(
            std::string("Файл сохранения повреждён: ожидалось число (") +
            what + ")"
        );
    }
}

std::size_t parseSize(const std::string& token, const char* what) {
    const int value = parseInt(token, what);

    if (value < 0) {
        throw std::runtime_error(
            std::string("Файл сохранения повреждён: ожидалось неотрицательное число (") +
            what + ")"
        );
    }

    return static_cast<std::size_t>(value);
}

const std::string& tokenAt(
    const std::vector<std::string>& tokens,
    std::size_t index,
    const char* what
) {
    if (tokens.size() <= index) {
        throw std::runtime_error(
            std::string("Файл сохранения повреждён: не хватает поля ") + what
        );
    }

    return tokens[index];
}

std::size_t readCount(const std::vector<std::string>& tokens) {
    return parseSize(tokenAt(tokens, 1, "количество записей"), "количество записей");
}

const std::string& requireStatus(const std::string& raw) {
    static const char* known[] = {"pending", "paid", "shipped", "delivered", "cancelled"};

    for (const char* candidate : known) {
        if (raw == candidate) {
            return raw;
        }
    }

    throw std::runtime_error("Файл сохранения повреждён: неизвестный статус '" + raw + "'");
}

const std::string& requireDeliveryKey(const std::string& raw) {
    static const char* known[] = {"courier", "pickup", "post"};

    for (const char* candidate : known) {
        if (raw == candidate) {
            return raw;
        }
    }

    throw std::runtime_error("Файл сохранения повреждён: неизвестная доставка '" + raw + "'");
}

void appendOrder(std::string& body, const OrderData& order) {
    body += "O " + std::to_string(order.id) +
            " " + encodeToken(order.clientId) +
            " " + encodeToken(order.region) +
            " " + order.status +
            " " + order.deliveryKey +
            " " + std::to_string(order.createdAtEpoch) +
            " " + number(order.discountAmount) +
            " " + number(order.cashback) +
            " " + number(order.paidAmount) +
            " " + (order.freeDelivery ? "1" : "0") + "\n";

    for (const OrderItemData& item : order.items) {
        body += "OI " + std::to_string(item.productId) +
                " " + std::to_string(item.quantity) +
                " " + number(item.priceAtOrder) +
                " " + number(item.weightAtOrder) + "\n";
    }

    for (const std::string& promotion : order.appliedDiscounts) {
        body += "OP " + encodeToken(promotion) + "\n";
    }
}

}

std::string ShopMemento::serializeBody() const {
    std::string body;

    // Категория «Настройки магазина».
    const ShopSettingsData& settings = shopSettings;
    body += "SETTINGS " + std::to_string(settings.maxActiveOrders) +
            " " + encodeToken(settings.mainWarehouseName) +
            " " + std::to_string(settings.mainWarehouseCapacity) +
            " " + encodeToken(settings.branchWarehouseName) +
            " " + std::to_string(settings.branchWarehouseCapacity) +
            " " + settings.defaultDeliveryKey + "\n";

    // Категория «Каталог товаров».
    body += "PRODUCTS " + std::to_string(productsData.size()) + "\n";

    for (const ProductData& product : productsData) {
        body += "P " + std::to_string(product.id) +
                " " + encodeToken(product.typeName) +
                " " + encodeToken(product.category) +
                " " + encodeToken(product.name) +
                " " + number(product.price) +
                " " + number(product.weight) +
                " " + std::to_string(product.quantity) + "\n";
    }

    // Категория «Складские остатки».
    body += "WAREHOUSE_STOCK " + std::to_string(warehouseStock.size()) + "\n";

    for (const WarehouseStockData& stock : warehouseStock) {
        body += "WS " + encodeToken(stock.warehouseName) +
                " " + std::to_string(stock.productId) +
                " " + std::to_string(stock.quantity) + "\n";
    }

    // Категории «Заказы» и «Активные акции/скидки» (в составе заказов).
    body += "ORDERS " + std::to_string(ordersData.size()) + "\n";

    for (const OrderData& order : ordersData) {
        appendOrder(body, order);
    }

    // Оборот (записи Observer-событий оплаты/возврата).
    body += "TURNOVER " + std::to_string(turnoverData.size()) + "\n";

    for (const TurnoverData& entry : turnoverData) {
        body += "T " + std::to_string(entry.occurredAtEpoch) +
                " " + number(entry.amount) + "\n";
    }

    body += "END\n";

    return body;
}

ShopMemento ShopMemento::deserializeBody(const std::string& body) {
    ShopMemento memento;
    memento.version = VERSION;

    std::istringstream lines(body);
    std::string line;

    // SETTINGS
    if (!std::getline(lines, line) || line.rfind("SETTINGS ", 0) != 0) {
        throw std::runtime_error("Файл сохранения повреждён: нет раздела настроек");
    }

    {
        const auto tokens = splitTokens(line);

        memento.shopSettings.maxActiveOrders = parseSize(tokenAt(tokens, 1, "лимит заказов"), "лимит заказов");
        memento.shopSettings.mainWarehouseName = decodeToken(tokenAt(tokens, 2, "имя склада"));
        memento.shopSettings.mainWarehouseCapacity = parseSize(tokenAt(tokens, 3, "вместимость"), "вместимость");
        memento.shopSettings.branchWarehouseName = decodeToken(tokenAt(tokens, 4, "имя склада"));
        memento.shopSettings.branchWarehouseCapacity = parseSize(tokenAt(tokens, 5, "вместимость"), "вместимость");
        memento.shopSettings.defaultDeliveryKey = requireDeliveryKey(tokenAt(tokens, 6, "доставка"));
    }

    // PRODUCTS
    if (!std::getline(lines, line) || line.rfind("PRODUCTS ", 0) != 0) {
        throw std::runtime_error("Файл сохранения повреждён: нет раздела каталога");
    }

    {
        const std::size_t count = readCount(splitTokens(line));

        for (std::size_t i = 0; i < count; ++i) {
            if (!std::getline(lines, line)) {
                throw std::runtime_error("Файл сохранения повреждён: каталог оборван");
            }

            const auto tokens = splitTokens(line);

            ProductData product;
            product.id = parseInt(tokenAt(tokens, 1, "ID"), "ID");
            product.typeName = decodeToken(tokenAt(tokens, 2, "тип"));
            product.category = decodeToken(tokenAt(tokens, 3, "категория"));
            product.name = decodeToken(tokenAt(tokens, 4, "название"));
            product.price = parseDouble(tokenAt(tokens, 5, "цена"), "цена");
            product.weight = parseDouble(tokenAt(tokens, 6, "масса"), "масса");
            product.quantity = parseInt(tokenAt(tokens, 7, "остаток"), "остаток");

            memento.productsData.push_back(std::move(product));
        }
    }

    // WAREHOUSE_STOCK
    if (!std::getline(lines, line) || line.rfind("WAREHOUSE_STOCK ", 0) != 0) {
        throw std::runtime_error("Файл сохранения повреждён: нет раздела остатков");
    }

    {
        const std::size_t count = readCount(splitTokens(line));

        for (std::size_t i = 0; i < count; ++i) {
            if (!std::getline(lines, line)) {
                throw std::runtime_error("Файл сохранения повреждён: остатки оборваны");
            }

            const auto tokens = splitTokens(line);

            WarehouseStockData stock;
            stock.warehouseName = decodeToken(tokenAt(tokens, 1, "склад"));
            stock.productId = parseInt(tokenAt(tokens, 2, "ID"), "ID");
            stock.quantity = parseInt(tokenAt(tokens, 3, "остаток"), "остаток");

            memento.warehouseStock.push_back(std::move(stock));
        }
    }

    // ORDERS
    if (!std::getline(lines, line) || line.rfind("ORDERS ", 0) != 0) {
        throw std::runtime_error("Файл сохранения повреждён: нет раздела заказов");
    }

    {
        const std::size_t count = readCount(splitTokens(line));

        for (std::size_t i = 0; i < count; ++i) {
            if (!std::getline(lines, line)) {
                throw std::runtime_error("Файл сохранения повреждён: заказы оборваны");
            }

            if (line.rfind("O ", 0) != 0) {
                throw std::runtime_error("Файл сохранения повреждён: ожидался заказ");
            }

            OrderData order;
            {
                const auto tokens = splitTokens(line);

                order.id = parseInt(tokenAt(tokens, 1, "ID заказа"), "ID заказа");
                order.clientId = decodeToken(tokenAt(tokens, 2, "клиент"));
                order.region = decodeToken(tokenAt(tokens, 3, "регион"));
                order.status = requireStatus(tokenAt(tokens, 4, "статус"));
                order.deliveryKey = requireDeliveryKey(tokenAt(tokens, 5, "доставка"));
                order.createdAtEpoch = parseInt(tokenAt(tokens, 6, "дата"), "дата");
                order.discountAmount = parseDouble(tokenAt(tokens, 7, "скидка"), "скидка");
                order.cashback = parseDouble(tokenAt(tokens, 8, "кэшбэк"), "кэшбэк");
                order.paidAmount = parseDouble(tokenAt(tokens, 9, "оплата"), "оплата");
                order.freeDelivery = tokenAt(tokens, 10, "бесплатная доставка") == "1";
            }

            // Строки и акции текущего заказа — до следующего «O » или END.
            while (true) {
                const std::streampos mark = lines.tellg();

                if (!std::getline(lines, line)) {
                    throw std::runtime_error("Файл сохранения повреждён: заказ оборван");
                }

                if (line.rfind("OI ", 0) == 0) {
                    const auto tokens = splitTokens(line);

                    OrderItemData item;
                    item.productId = parseInt(tokenAt(tokens, 1, "ID товара"), "ID товара");
                    item.quantity = parseInt(tokenAt(tokens, 2, "количество"), "количество");
                    item.priceAtOrder = parseDouble(tokenAt(tokens, 3, "цена строки"), "цена строки");
                    item.weightAtOrder = parseDouble(tokenAt(tokens, 4, "масса строки"), "масса строки");

                    order.items.push_back(std::move(item));

                    continue;
                }

                if (line.rfind("OP ", 0) == 0) {
                    order.appliedDiscounts.push_back(decodeToken(line.substr(3)));

                    continue;
                }

                if (
                    line.rfind("O ", 0) == 0 ||
                    line.rfind("TURNOVER ", 0) == 0 ||
                    line.rfind("END") == 0
                ) {
                    // Следующий заказ, раздел оборота или конец тела:
                    // вернуть строку в поток.
                    lines.clear();
                    lines.seekg(mark);

                    break;
                }

                throw std::runtime_error("Файл сохранения повреждён: лишние данные в заказе");
            }

            memento.ordersData.push_back(std::move(order));
        }
    }

    // TURNOVER
    if (!std::getline(lines, line) || line.rfind("TURNOVER ", 0) != 0) {
        throw std::runtime_error("Файл сохранения повреждён: нет раздела оборота");
    }

    {
        const std::size_t count = readCount(splitTokens(line));

        for (std::size_t i = 0; i < count; ++i) {
            if (!std::getline(lines, line)) {
                throw std::runtime_error("Файл сохранения повреждён: оборот оборван");
            }

            const auto tokens = splitTokens(line);

            TurnoverData entry;
            entry.occurredAtEpoch = parseInt(tokenAt(tokens, 1, "дата оборота"), "дата оборота");
            entry.amount = parseDouble(tokenAt(tokens, 2, "сумма оборота"), "сумма оборота");

            memento.turnoverData.push_back(std::move(entry));
        }
    }

    // END
    if (!std::getline(lines, line) || line != "END") {
        throw std::runtime_error("Файл сохранения повреждён: нет маркера конца");
    }

    return memento;
}
