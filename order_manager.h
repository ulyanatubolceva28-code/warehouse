#pragma once

#include "i_observer.h"
#include "i_order_service.h"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

class OrderManager final : public IOrderService, public IObserver {
public:
    explicit OrderManager(std::size_t maxActiveOrders = 5);
    ~OrderManager() override;

    std::shared_ptr<Order> createOrder(
        const std::string& clientId,
        const std::string& region,
        const std::vector<lab2::Product>& products,
        std::shared_ptr<DeliveryStrategy> delivery
    ) override;

    double getTurnover(
        std::chrono::system_clock::time_point from,
        std::chrono::system_clock::time_point to
    ) const override;

    double getTotalTurnover() const noexcept;
    std::size_t getUniqueClientsCount() const override;
    std::size_t getActiveOrderCount(const std::string& clientId) const;
    std::size_t getStatusCount(OrderStatus status) const;
    std::size_t getOrderCount() const noexcept;
    std::size_t getMaxActiveOrders() const noexcept;

    // Доступ координатора (посреднику) к созданным заказам.
    std::shared_ptr<Order> findOrder(int orderId) const;
    const std::vector<std::shared_ptr<Order>>& getOrders() const noexcept;

    struct TurnoverEntry {
        std::chrono::system_clock::time_point occurredAt;
        double amount;
    };

    const std::vector<TurnoverEntry>& getTurnoverEntries() const noexcept;

    // --- Восстановление состояния из снимка (работа №5) ---
    // Выравнивание счётчика ID заказов после загрузки (max ID + 1).
    static void seedOrderIdCounter(int maxOrderId);

    // Регистрация восстановленного заказа: подписка менеджера на его
    // события (attachObserver) и пересборка агрегатов статистики.
    void restoreOrder(const std::shared_ptr<Order>& order);

    // Восстановление записей оборота (Observer-история оплаты/возврата).
    void restoreTurnover(const std::vector<TurnoverEntry>& entries);

    void setMaxActiveOrders(std::size_t limit) noexcept;

    void onOrderEvent(const OrderEvent& event) override;

private:
    static bool isActiveStatus(OrderStatus status) noexcept;

    static std::atomic<int> nextOrderId_;

    std::size_t maxActiveOrders_;
    std::vector<std::shared_ptr<Order>> orders_;
    std::unordered_map<std::string, std::size_t> activeOrderCounts_;
    std::unordered_map<OrderStatus, std::size_t> statusCounts_;
    std::unordered_set<std::string> clients_;
    std::vector<TurnoverEntry> turnoverEntries_;
    double totalTurnover_;
};