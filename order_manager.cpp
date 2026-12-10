#include "order_manager.h"

#include "logging_proxy.h"

#include <stdexcept>
#include <string>
#include <utility>

std::atomic<int> OrderManager::nextOrderId_{1};

OrderManager::OrderManager(std::size_t maxActiveOrders)
    : maxActiveOrders_(maxActiveOrders),
      totalTurnover_(0.0) {
    if (maxActiveOrders_ == 0) {
        throw std::invalid_argument("Лимит активных заказов должен быть больше нуля");
    }
}

OrderManager::~OrderManager() {
    for (const std::shared_ptr<Order>& order : orders_) {
        order->detachObserver(this);
    }
}

bool OrderManager::isActiveStatus(OrderStatus status) noexcept {
    return status == OrderStatus::Pending ||
           status == OrderStatus::Paid ||
           status == OrderStatus::Shipped;
}

std::shared_ptr<Order> OrderManager::createOrder(
    const std::string& clientId,
    const std::string& region,
    const std::vector<lab2::Product>& products,
    std::shared_ptr<DeliveryStrategy> delivery
) {
    if (clientId.empty()) {
        throw std::invalid_argument("ID клиента не может быть пустым");
    }

    if (!delivery) {
        throw std::invalid_argument("Для создания заказа нужно выбрать доставку");
    }

    if (getActiveOrderCount(clientId) >= maxActiveOrders_) {
        throw std::runtime_error("Клиент достиг лимита активных заказов");
    }

    const int id = nextOrderId_.fetch_add(1, std::memory_order_relaxed);

    auto order = std::make_shared<Order>(
        id,
        clientId,
        region,
        products,
        std::move(delivery)
    );

    orders_.push_back(order);

    try {
        order->attachObserver(this);
    } catch (...) {
        orders_.pop_back();
        throw;
    }

    ++activeOrderCounts_[clientId];
    ++statusCounts_[OrderStatus::Pending];
    clients_.insert(clientId);

    ServiceLoggingProxy::log(
        LogSource::Manager,
        "Создан заказ #" + std::to_string(order->getId())
    );

    return order;
}

double OrderManager::getTurnover(
    std::chrono::system_clock::time_point from,
    std::chrono::system_clock::time_point to
) const {
    if (from > to) {
        throw std::invalid_argument("Начало периода не может быть позже его конца");
    }

    double total = 0.0;

    for (const TurnoverEntry& entry : turnoverEntries_) {
        if (entry.occurredAt >= from && entry.occurredAt <= to) {
            total += entry.amount;
        }
    }

    return total;
}

double OrderManager::getTotalTurnover() const noexcept {
    return totalTurnover_;
}

std::size_t OrderManager::getUniqueClientsCount() const {
    return clients_.size();
}

std::size_t OrderManager::getActiveOrderCount(
    const std::string& clientId
) const {
    const auto it = activeOrderCounts_.find(clientId);

    if (it == activeOrderCounts_.end()) {
        return 0;
    }

    return it->second;
}

std::size_t OrderManager::getStatusCount(OrderStatus status) const {
    const auto it = statusCounts_.find(status);

    if (it == statusCounts_.end()) {
        return 0;
    }

    return it->second;
}

std::size_t OrderManager::getOrderCount() const noexcept {
    return orders_.size();
}

std::size_t OrderManager::getMaxActiveOrders() const noexcept {
    return maxActiveOrders_;
}

std::shared_ptr<Order> OrderManager::findOrder(int orderId) const {
    for (const std::shared_ptr<Order>& order : orders_) {
        if (order->getId() == orderId) {
            return order;
        }
    }

    return nullptr;
}

const std::vector<std::shared_ptr<Order>>& OrderManager::getOrders() const noexcept {
    return orders_;
}

void OrderManager::onOrderEvent(const OrderEvent& event) {
    const auto oldStatusIt = statusCounts_.find(event.oldStatus);

    if (oldStatusIt != statusCounts_.end() && oldStatusIt->second > 0) {
        --oldStatusIt->second;

        if (oldStatusIt->second == 0) {
            statusCounts_.erase(oldStatusIt);
        }
    }

    ++statusCounts_[event.newStatus];

    const bool wasActive = isActiveStatus(event.oldStatus);
    const bool isActive = isActiveStatus(event.newStatus);

    if (wasActive && !isActive) {
        const auto activeIt = activeOrderCounts_.find(event.clientId);

        if (activeIt != activeOrderCounts_.end()) {
            if (activeIt->second > 1) {
                --activeIt->second;
            } else {
                activeOrderCounts_.erase(activeIt);
            }
        }
    } else if (!wasActive && isActive) {
        ++activeOrderCounts_[event.clientId];
    }

    double turnoverChange = 0.0;

    if (event.newStatus == OrderStatus::Paid) {
        turnoverChange = event.amount;
    } else if (
        event.oldStatus == OrderStatus::Paid &&
        event.newStatus == OrderStatus::Cancelled
    ) {
        turnoverChange = -event.amount;
    }

    if (turnoverChange != 0.0) {
        turnoverEntries_.push_back({event.occurredAt, turnoverChange});
        totalTurnover_ += turnoverChange;
    }

    ServiceLoggingProxy::log(
        LogSource::Order,
        "Заказ #" +
            std::to_string(event.orderId) +
            ": " +
            toString(event.oldStatus) +
            " -> " +
            toString(event.newStatus)
    );
}
// --- Восстановление состояния из снимка (работа №5) ---

void OrderManager::seedOrderIdCounter(int maxOrderId) {
    // Счётчик только растёт: после загрузки снимка новые заказы
    // получают ID, не конфликтующие с восстановленными.
    const int next = maxOrderId + 1;

    int current = nextOrderId_.load(std::memory_order_relaxed);

    while (current < next && !nextOrderId_.compare_exchange_weak(
        current, next, std::memory_order_relaxed
    )) {
    }
}

void OrderManager::restoreOrder(const std::shared_ptr<Order>& order) {
    if (!order) {
        throw std::invalid_argument("Восстановленный заказ не может быть пустым");
    }

    orders_.push_back(order);

    try {
        // Подписки восстанавливаются один раз: менеджер снова
        // Observer своего заказа (№2), события продолжают считаться.
        order->attachObserver(this);
    } catch (...) {
        orders_.pop_back();
        throw;
    }

    const std::string& clientId = order->getClientId();

    if (isActiveStatus(order->getStatus())) {
        ++activeOrderCounts_[clientId];
    }

    ++statusCounts_[order->getStatus()];
    clients_.insert(clientId);
}

void OrderManager::restoreTurnover(
    const std::vector<TurnoverEntry>& entries
) {
    turnoverEntries_ = entries;
    totalTurnover_ = 0.0;

    for (const TurnoverEntry& entry : entries) {
        totalTurnover_ += entry.amount;
    }
}

void OrderManager::setMaxActiveOrders(std::size_t limit) noexcept {
    maxActiveOrders_ = limit;
}

const std::vector<OrderManager::TurnoverEntry>&
OrderManager::getTurnoverEntries() const noexcept {
    return turnoverEntries_;
}
