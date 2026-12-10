#pragma once

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

// --- Структуры данных для каждой категории состояния (работа №5) ---

// Каталог товаров: id, название, тип, категория, цена, вес, остаток.
struct ProductData {
    int id = 0;
    std::string typeName;   // Smartphone, Laptop, TShirt, Jacket, Milk, Bread
    std::string category;   // «Электроника», «Одежда», «Продукты» (№1)
    std::string name;
    double price = 0.0;
    double weight = 0.0;
    int quantity = 0;
};

// Складские остатки: позиция на конкретном складе.
struct WarehouseStockData {
    std::string warehouseName;
    int productId = 0;
    int quantity = 0;
};

// Строка заказа: снимок позиции на момент заказа.
struct OrderItemData {
    int productId = 0;
    int quantity = 0;
    double priceAtOrder = 0.0;
    double weightAtOrder = 0.0;
};

// Заказ: состав, статус, дата, доставка, применённые скидки.
struct OrderData {
    int id = 0;
    std::string clientId;
    std::string region;
    std::string status;          // pending/paid/shipped/delivered/cancelled
    std::string deliveryKey;     // courier/pickup/post
    std::int64_t createdAtEpoch = 0;
    double discountAmount = 0.0;
    double cashback = 0.0;
    double paidAmount = 0.0;
    bool freeDelivery = false;
    std::vector<OrderItemData> items;
    std::vector<std::string> appliedDiscounts;  // типы применённых акций
};

// Настройки магазина: лимиты и конфигурация складов.
struct ShopSettingsData {
    std::size_t maxActiveOrders = 5;
    std::string mainWarehouseName;
    std::size_t mainWarehouseCapacity = 10;
    std::string branchWarehouseName;
    std::size_t branchWarehouseCapacity = 5;
    std::string defaultDeliveryKey = "courier";
};

// Оборот: запись Observer-события оплаты/возврата.
struct TurnoverData {
    std::int64_t occurredAtEpoch = 0;
    double amount = 0.0;
};

// --- Паттерн «Снимок» (Memento, работа №5) ---
// ShopMemento хранит сериализованную копию полного состояния магазина:
// каталог, складские остатки, заказы, активные скидки (в составе
// заказов), настройки, версию формата и контрольную сумму.
class ShopMemento {
public:
    static constexpr int VERSION = 1;

    std::vector<ProductData> productsData;
    std::vector<WarehouseStockData> warehouseStock;
    std::vector<OrderData> ordersData;
    std::vector<TurnoverData> turnoverData;
    ShopSettingsData shopSettings;
    int version = VERSION;
    std::uint32_t checksum = 0;  // CRC32 тела сохранения

    // Сериализация состояния в текст тела файла (без заголовка).
    std::string serializeBody() const;

    // Разбор тела файла в снимок с проверкой структуры.
    // Ошибка чтения/структуры — std::runtime_error.
    static ShopMemento deserializeBody(const std::string& body);
};

// Экранирование строковых полей: пробел и спецсимволы внутри токена.
std::string encodeToken(const std::string& value);
std::string decodeToken(const std::string& value);
