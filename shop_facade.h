#pragma once

#include <memory>
#include <string>
#include <utility>
#include <vector>

class ShopMediator;
class ILogger;
class LoggingProxy;
class ShopMemento;
struct TurnoverData;

// Фасад (Facade): единый прикладной вход для всех действий пользователя.
// Только делегирует посреднику/подсистемам — не дублирует цены, скидки
// и расчёт доставки. Команды (Command) выполняются только через фасад.
// Подсистема логирования (работа №4) внедрена полем logger_ — единая
// точка журналирования для всех действий пользователя и команд
// set_logger/set_format.
class ShopFacade {
public:
    // logger — сменный приёмник журнала (LoggingProxy из работы №4).
    explicit ShopFacade(std::shared_ptr<ILogger> logger);

    // Деструктор объявлен здесь и определён в .cpp, где ShopMediator
    // — полный тип (требование std::unique_ptr).
    ~ShopFacade();

    // --- Управление журналом (Proxy: смена логгера и формата на лету) ---
    std::string setLogger(const std::string& type, const std::string& filename = "");
    std::string setFormat(const std::string& type);
    std::string currentLoggerSettings() const;

    // --- Снимки состояния (Memento, работа №5) ---
    // Originator-методы: создать снимок полного состояния и
    // восстановиться из него. Восстановление полностью заменяет
    // рабочее состояние; ошибка снимка ничего не изменяет.
    ShopMemento createMemento() const;
    void restoreMemento(const ShopMemento& memento);

    // Сохранение/загрузка в файл (RAII + валидация: сигнатура,
    // версия, CRC32 тела). Возвращают сообщение для REPL.
    std::string saveShop(const std::string& filename);
    std::string loadShop(const std::string& filename);


    // --- Товары ---
    std::string addProduct(
        const std::string& typeName,
        const std::string& name,
        double price,
        int quantity
    );
    std::string changePrice(int productId, double newPrice);
    std::string changeQuantity(int productId, int delta);
    std::string removeProduct(int productId);
    std::string transferProduct(
        int productId,
        const std::string& fromWarehouse,
        const std::string& toWarehouse
    );
    std::string showProducts();

    // --- Заказы ---
    std::string createOrder(
        const std::string& clientId,
        const std::string& region,
        const std::vector<std::pair<int, int>>& lines,
        const std::string& deliveryName
    );
    std::string confirmPayment(int orderId);
    std::string shipOrder(int orderId);
    std::string confirmDelivery(int orderId);
    std::string cancelOrder(int orderId);
    std::string applyPromotion(int orderId, const std::string& promoName);
    std::string showOrders();
    std::string showOrder(int orderId);
    std::string showStatistics();
    std::string showSettings();
    std::string helpText() const;

private:
    std::unique_ptr<ShopMediator> mediator_;
    std::shared_ptr<ILogger> logger_;
};
