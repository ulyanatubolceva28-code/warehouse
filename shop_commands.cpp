#include "shop_commands.h"

#include "demo_lab1.h"
#include "demo_lab2.h"

#include <iostream>

// --- Команды товаров ---

void AddProductCommand::execute() {
    std::cout << facade_.addProduct(typeName, name, price, quantity) << '\n';
}

void ChangePriceCommand::execute() {
    std::cout << facade_.changePrice(productId, newPrice) << '\n';
}

void ChangeQuantityCommand::execute() {
    std::cout << facade_.changeQuantity(productId, delta) << '\n';
}

void RemoveProductCommand::execute() {
    std::cout << facade_.removeProduct(productId) << '\n';
}

void TransferProductCommand::execute() {
    std::cout
        << facade_.transferProduct(productId, fromWarehouse, toWarehouse)
        << '\n';
}

void ShowProductsCommand::execute() {
    std::cout << facade_.showProducts() << '\n';
}

// --- Команды заказов ---

void CreateOrderCommand::execute() {
    std::cout
        << facade_.createOrder(clientId, region, lines, deliveryName)
        << '\n';
}

void ConfirmPaymentCommand::execute() {
    std::cout << facade_.confirmPayment(orderId) << '\n';
}

void ShipOrderCommand::execute() {
    std::cout << facade_.shipOrder(orderId) << '\n';
}

void ConfirmDeliveryCommand::execute() {
    std::cout << facade_.confirmDelivery(orderId) << '\n';
}

void CancelOrderCommand::execute() {
    std::cout << facade_.cancelOrder(orderId) << '\n';
}

void ApplyPromoCommand::execute() {
    std::cout << facade_.applyPromotion(orderId, promoName) << '\n';
}

void ShowOrdersCommand::execute() {
    std::cout << facade_.showOrders() << '\n';
}

void ShowOrderCommand::execute() {
    std::cout << facade_.showOrder(orderId) << '\n';
}

// --- Информационные команды ---

void ShowStatisticsCommand::execute() {
    std::cout << facade_.showStatistics() << '\n';
}

void ShowSettingsCommand::execute() {
    std::cout << facade_.showSettings() << '\n';
}

void HelpCommand::execute() {
    std::cout << facade_.helpText() << '\n';
}

// --- Команды управления журналом (работа №4) ---

void SetLoggerCommand::execute() {
    std::cout << facade_.setLogger(type, filename) << '\n';
}

void SetFormatCommand::execute() {
    std::cout << facade_.setFormat(type) << '\n';
}

void ShowLogSettingsCommand::execute() {
    std::cout << facade_.currentLoggerSettings() << '\n';
}

// --- Команды сохранения/загрузки состояния (работа №5) ---

void SaveShopCommand::execute() {
    std::cout << facade_.saveShop(filename) << '\n';
}

void LoadShopCommand::execute() {
    std::cout << facade_.loadShop(filename) << '\n';
}

void DemoCommand::execute() {
    if (labNumber == 1) {
        std::cout << "=== Демонстрация прежних сценариев лабы №1 (склад) ===\n";
        runLab1Demo();
    } else {
        std::cout << "=== Демонстрация прежних сценариев лабы №2 (заказы) ===\n";
        runLab2Demo();
    }
}
