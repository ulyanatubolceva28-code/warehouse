#pragma once

#include "shop_facade.h"

#include <string>
#include <utility>
#include <vector>

// Паттерн «Команда»: каждое действие пользователя — объект команды
// с параметрами. Обработчик ввода (Chain of Responsibility) только
// распознаёт ввод и заполняет параметры; выполнение торговой операции
// идёт через прикладной вход (фасад), а не внутри обработчика.

class ShopCommand {
public:
    virtual ~ShopCommand() = default;
    virtual void execute() = 0;
};

// --- Команды товаров ---

class AddProductCommand final : public ShopCommand {
public:
    explicit AddProductCommand(ShopFacade& facade) : facade_(facade) {}
    void execute() override;

    std::string typeName;
    std::string name;
    double price = 0.0;
    int quantity = 0;

private:
    ShopFacade& facade_;
};

class ChangePriceCommand final : public ShopCommand {
public:
    explicit ChangePriceCommand(ShopFacade& facade) : facade_(facade) {}
    void execute() override;

    int productId = 0;
    double newPrice = 0.0;

private:
    ShopFacade& facade_;
};

class ChangeQuantityCommand final : public ShopCommand {
public:
    explicit ChangeQuantityCommand(ShopFacade& facade) : facade_(facade) {}
    void execute() override;

    int productId = 0;
    int delta = 0;

private:
    ShopFacade& facade_;
};

class RemoveProductCommand final : public ShopCommand {
public:
    explicit RemoveProductCommand(ShopFacade& facade) : facade_(facade) {}
    void execute() override;

    int productId = 0;

private:
    ShopFacade& facade_;
};

class TransferProductCommand final : public ShopCommand {
public:
    explicit TransferProductCommand(ShopFacade& facade) : facade_(facade) {}
    void execute() override;

    int productId = 0;
    std::string fromWarehouse;
    std::string toWarehouse;

private:
    ShopFacade& facade_;
};

class ShowProductsCommand final : public ShopCommand {
public:
    explicit ShowProductsCommand(ShopFacade& facade) : facade_(facade) {}
    void execute() override;

private:
    ShopFacade& facade_;
};

// --- Команды заказов ---

class CreateOrderCommand final : public ShopCommand {
public:
    explicit CreateOrderCommand(ShopFacade& facade) : facade_(facade) {}
    void execute() override;

    std::string clientId;
    std::string region;
    std::vector<std::pair<int, int>> lines;  // пары «ID позиции : количество»
    std::string deliveryName;

private:
    ShopFacade& facade_;
};

class ConfirmPaymentCommand final : public ShopCommand {
public:
    explicit ConfirmPaymentCommand(ShopFacade& facade) : facade_(facade) {}
    void execute() override;

    int orderId = 0;

private:
    ShopFacade& facade_;
};

class ShipOrderCommand final : public ShopCommand {
public:
    explicit ShipOrderCommand(ShopFacade& facade) : facade_(facade) {}
    void execute() override;

    int orderId = 0;

private:
    ShopFacade& facade_;
};

class ConfirmDeliveryCommand final : public ShopCommand {
public:
    explicit ConfirmDeliveryCommand(ShopFacade& facade) : facade_(facade) {}
    void execute() override;

    int orderId = 0;

private:
    ShopFacade& facade_;
};

class CancelOrderCommand final : public ShopCommand {
public:
    explicit CancelOrderCommand(ShopFacade& facade) : facade_(facade) {}
    void execute() override;

    int orderId = 0;

private:
    ShopFacade& facade_;
};

class ApplyPromoCommand final : public ShopCommand {
public:
    explicit ApplyPromoCommand(ShopFacade& facade) : facade_(facade) {}
    void execute() override;

    int orderId = 0;
    std::string promoName;

private:
    ShopFacade& facade_;
};

class ShowOrdersCommand final : public ShopCommand {
public:
    explicit ShowOrdersCommand(ShopFacade& facade) : facade_(facade) {}
    void execute() override;

private:
    ShopFacade& facade_;
};

class ShowOrderCommand final : public ShopCommand {
public:
    explicit ShowOrderCommand(ShopFacade& facade) : facade_(facade) {}
    void execute() override;

    int orderId = 0;

private:
    ShopFacade& facade_;
};

// --- Информационные команды ---

class ShowStatisticsCommand final : public ShopCommand {
public:
    explicit ShowStatisticsCommand(ShopFacade& facade) : facade_(facade) {}
    void execute() override;

private:
    ShopFacade& facade_;
};

class ShowSettingsCommand final : public ShopCommand {
public:
    explicit ShowSettingsCommand(ShopFacade& facade) : facade_(facade) {}
    void execute() override;

private:
    ShopFacade& facade_;
};

class HelpCommand final : public ShopCommand {
public:
    explicit HelpCommand(ShopFacade& facade) : facade_(facade) {}
    void execute() override;

private:
    ShopFacade& facade_;
};

// --- Команды управления журналом (работа №4) ---

class SetLoggerCommand final : public ShopCommand {
public:
    explicit SetLoggerCommand(ShopFacade& facade) : facade_(facade) {}
    void execute() override;

    std::string type;      // "console" | "file" | "null"
    std::string filename;  // для type == "file"

private:
    ShopFacade& facade_;
};

class SetFormatCommand final : public ShopCommand {
public:
    explicit SetFormatCommand(ShopFacade& facade) : facade_(facade) {}
    void execute() override;

    std::string type;  // "text" | "json" | "csv"

private:
    ShopFacade& facade_;
};

class ShowLogSettingsCommand final : public ShopCommand {
public:
    explicit ShowLogSettingsCommand(ShopFacade& facade) : facade_(facade) {}
    void execute() override;

private:
    ShopFacade& facade_;
};

// --- Команды сохранения/загрузки состояния (работа №5) ---

class SaveShopCommand final : public ShopCommand {
public:
    explicit SaveShopCommand(ShopFacade& facade) : facade_(facade) {}
    void execute() override;

    std::string filename;

private:
    ShopFacade& facade_;
};

class LoadShopCommand final : public ShopCommand {
public:
    explicit LoadShopCommand(ShopFacade& facade) : facade_(facade) {}
    void execute() override;

    std::string filename;

private:
    ShopFacade& facade_;
};

// Единственная команда без фасада — и это осознанное решение: команда
// показывает сохранившиеся сценарии прежних работ №1–2, которые по ТЗ
// демонстрируются в исходном виде, обращаясь к подсистемам напрямую
// (склад/фабрика/итератор №1, заказы/акции/прокси №2). Никакой торговой
// операции пользователя здесь нет, поэтому делегировать фасаду нечего.
// Все торговые команды, напротив, выполняются только через фасад.
class DemoCommand final : public ShopCommand {
public:
    DemoCommand() = default;
    void execute() override;

    int labNumber = 1;  // 1 или 2 — какая прежняя демонстрация запускается
};