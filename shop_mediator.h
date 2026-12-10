#pragma once

#include "shop_memento.h"
#include "warehouse.h"

#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

class Order;
class OrderManager;
class DeliveryStrategy;
class IOrderService;
class ILogger;

// Посредник (Mediator): единственное место координации подсистем.
// Знает склады №1, сервис заказов №2 (менеджер + логирующий прокси)
// и доставки №2, но подсистемы не ссылаются друг на друга напрямую.
//
// Подсистема логирования (работа №4): посредник получает сменный
// приёмник журнала (ILogger, обычно LoggingProxy) от фасада и пишет
// в него операции склада (WAREHOUSE) и изменения цен (PRICE) —
// источники по категориям ТЗ работы №4.
//
// Денежный контракт (унаследован от работ №1–2, что допустимо по ТЗ для
// ранее написанного кода): суммы хранятся и вычисляются в double рублях,
// денежные обёртки Price и модели заказов/скидок не менялись. Правило
// округления: денежный ввод пользователя преобразуется в Price на границе
// приложения (InputHandler::parseDouble -> ShopMediator::addProduct /
// changePrice -> Product::setPrice -> Price::setValue, где проверяются
// неотрицательность и корректность числа); при выводе все суммы
// отображаются с точностью до копейки (std::setprecision(2)). Новых
// расчётов сумм в фасаде и посреднике нет — они только делегируют
// подсистемам №1–2, поэтому источник всех сумм остаётся единым.
//
// Модель учёта остатков (документирована в README):
//   при создании заказа остаток списывается со склада, строка заказа
//   фиксирует цену и массу снимком; при отмене до отправки остаток
//   восстанавливается ровно один раз; при отмене оплаченного заказа
//   менеджер №2 вычитает сумму из оборота (документированный возврат).
class ShopMediator {
public:
    ShopMediator(
        std::string mainWarehouseName,
        std::string branchWarehouseName,
        std::size_t maxActiveOrders,
        std::shared_ptr<ILogger> logger
    );

    // --- Товары (склад №1) ---
    int addProduct(
        const std::string& typeName,
        const std::string& name,
        double price,
        int quantity
    );
    void changePrice(int productId, double newPrice);
    void changeQuantity(int productId, int delta);
    void removeProduct(int productId);
    void transferProduct(
        int productId,
        const std::string& fromWarehouse,
        const std::string& toWarehouse
    );
    void printCatalog() const;

    // --- Заказы (координация склада №1 и сервиса №2) ---
    std::shared_ptr<Order> createOrder(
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

    void printOrders() const;
    void printOrder(int orderId) const;
    void printStatistics() const;
    void printSettings() const;

    // --- Снимки состояния (Memento, работа №5) ---
    // Originator: фасад-посредник умеет создать снимок полного состояния
    // и атомарно восстановиться из него (полная замена данных; ошибка
    // разбора снимка не оставляет частично загруженный проект).
    ShopMemento createMemento() const;
    void restoreMemento(const ShopMemento& memento);

private:
    // Запись события в журнал подсистемы №4 с заданным уровнем.
    void writeLog(const std::string& source, const std::string& message);

    struct Reservation {
        int productId;
        int quantity;
    };

    struct DraftLine {
        Product* item;
        Warehouse* source;
        int quantity;
    };

    std::string mainWarehouseName() const;
    Warehouse& warehouseByName(const std::string& name);
    Warehouse* findProductWarehouse(int productId);
    Product& requireProduct(int productId);
    std::shared_ptr<Order> requireOrder(int orderId) const;
    std::shared_ptr<DeliveryStrategy> requireDelivery(const std::string& name) const;
    double totalCostSafe(const Order& order) const;

    // Возвращает списанные остатки по черновику заказа (компенсация сбоя).
    void restoreStock(const std::vector<DraftLine>& drafts) noexcept;

    // Регистрирует подготовленные резервы одним шагом: при сбое
    // частично добавленные связи откатываются — шаг атомарен.
    void registerReservations(
        int orderId,
        std::vector<Reservation>&& prepared
    );
    void releaseReservations(int orderId);

    Warehouse mainWarehouse_;
    Warehouse branchWarehouse_;

    std::shared_ptr<OrderManager> manager_;
    std::shared_ptr<IOrderService> service_;  // ServiceLoggingProxy поверх менеджера (№2)
    std::shared_ptr<ILogger> logger_;         // сменный приёмник журнала (№4)

    std::unordered_map<std::string, std::shared_ptr<DeliveryStrategy>> deliveries_;

    // Реестр связей «заказ — позиции каталога» (строка заказа хранит
    // снимок цены и не ссылается на изменяемый складской остаток).
    std::unordered_map<int, std::vector<Reservation>> reservationsByOrder_;
    std::unordered_map<int, std::unordered_set<int>> activeOrderIdsByProduct_;
};
