#include "order.h"

#include "discount_strategy.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <memory>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <utility>

static std::shared_ptr<DeliveryStrategy> cloneDelivery(
    const std::shared_ptr<DeliveryStrategy>& delivery
) {
    if (!delivery) {
        return nullptr;
    }

    std::unique_ptr<DeliveryStrategy> cloned = delivery->clone();

    if (!cloned) {
        throw std::logic_error("Не удалось скопировать стратегию доставки");
    }

    return std::shared_ptr<DeliveryStrategy>(std::move(cloned));
}

std::atomic<std::uint64_t> Order::nextCacheId_{1};

std::uint64_t Order::createCacheId() noexcept {
    return nextCacheId_.fetch_add(1, std::memory_order_relaxed);
}

Order::Order(
    int id,
    std::string clientId,
    std::string region,
    const std::vector<lab2::Product>& products,
    std::shared_ptr<DeliveryStrategy> delivery
)
    : id_(id),
      clientId_(std::move(clientId)),
      region_(std::move(region)),
      products_(products),
      delivery_(nullptr),
      status_(OrderStatus::Pending),
      createdAt_(std::chrono::system_clock::now()),
      discountAmount_(0.0),
      cashback_(0.0),
      paidAmount_(0.0),
      freeDelivery_(false),
      cacheId_(createCacheId()),
      revision_(0) {
    if (id_ <= 0) {
        throw std::invalid_argument("ID заказа должен быть больше нуля");
    }

    if (clientId_.empty()) {
        throw std::invalid_argument("ID клиента не может быть пустым");
    }

    if (region_.empty()) {
        throw std::invalid_argument("Регион не может быть пустым");
    }

    if (products_.empty()) {
        throw std::invalid_argument("В заказе должен быть хотя бы один товар");
    }

    if (delivery) {
        setDelivery(std::move(delivery));
    }
}

Order::Order(const Order& other)
    : IObservable(other),
      id_(other.id_),
      clientId_(other.clientId_),
      region_(other.region_),
      products_(other.products_),
      delivery_(cloneDelivery(other.delivery_)),
      status_(other.status_),
      createdAt_(other.createdAt_),
      discountAmount_(other.discountAmount_),
      cashback_(other.cashback_),
      paidAmount_(other.paidAmount_),
      freeDelivery_(other.freeDelivery_),
      appliedPromotions_(other.appliedPromotions_),
      cacheId_(createCacheId()),
      revision_(other.revision_) {
}

int Order::getId() const noexcept {
    return id_;
}

const std::string& Order::getClientId() const noexcept {
    return clientId_;
}

const std::string& Order::getRegion() const noexcept {
    return region_;
}

OrderStatus Order::getStatus() const noexcept {
    return status_;
}

const std::vector<lab2::Product>& Order::getProducts() const noexcept {
    return products_;
}

const std::vector<std::string>& Order::getAppliedPromotions() const noexcept {
    return appliedPromotions_;
}

const std::shared_ptr<DeliveryStrategy>& Order::getDelivery() const noexcept {
    return delivery_;
}

std::chrono::system_clock::time_point Order::getCreatedAt() const noexcept {
    return createdAt_;
}

std::uint64_t Order::getCacheId() const noexcept {
    return cacheId_;
}

std::uint64_t Order::getRevision() const noexcept {
    return revision_;
}

double Order::getProductsTotal() const noexcept {
    double total = 0.0;

    for (const lab2::Product& product : products_) {
        total += product.getTotalPrice();
    }

    return total;
}

double Order::getTotalWeight() const noexcept {
    double total = 0.0;

    for (const lab2::Product& product : products_) {
        total += product.getTotalWeight();
    }

    return total;
}

double Order::getDiscountAmount() const noexcept {
    return discountAmount_;
}

double Order::getCashback() const noexcept {
    return cashback_;
}

double Order::getPaidAmount() const noexcept {
    return paidAmount_;
}

double Order::getDeliveryCost() const {
    if (!delivery_) {
        throw std::logic_error("Для заказа не выбран способ доставки");
    }

    if (!delivery_->isAvailable(*this)) {
        throw std::runtime_error("Выбранный способ доставки больше недоступен");
    }

    if (freeDelivery_) {
        return 0.0;
    }

    return delivery_->getCost(*this);
}

double Order::getTotalCost() const {
    const double productsCost = std::max(
        0.0,
        getProductsTotal() - discountAmount_
    );

    return productsCost + getDeliveryCost();
}

bool Order::isFreeDelivery() const noexcept {
    return freeDelivery_;
}

bool Order::isActive() const noexcept {
    return status_ == OrderStatus::Pending ||
           status_ == OrderStatus::Paid ||
           status_ == OrderStatus::Shipped;
}

bool Order::hasPromotion(const std::string& promotion) const {
    return std::find(
        appliedPromotions_.begin(),
        appliedPromotions_.end(),
        promotion
    ) != appliedPromotions_.end();
}

void Order::ensurePending() const {
    if (status_ != OrderStatus::Pending) {
        throw std::logic_error("Изменять заказ можно только в статусе pending");
    }
}

void Order::markModified() noexcept {
    ++revision_;
}

bool Order::isAllowedTransition(
    OrderStatus from,
    OrderStatus to
) noexcept {
    switch (from) {
        case OrderStatus::Pending:
            return to == OrderStatus::Paid ||
                   to == OrderStatus::Cancelled;

        case OrderStatus::Paid:
            return to == OrderStatus::Shipped ||
                   to == OrderStatus::Cancelled;

        case OrderStatus::Shipped:
            return to == OrderStatus::Delivered;

        case OrderStatus::Delivered:
        case OrderStatus::Cancelled:
            return false;
    }

    return false;
}

void Order::restoreState(
    OrderStatus status,
    std::chrono::system_clock::time_point createdAt,
    double discountAmount,
    double cashback,
    double paidAmount,
    bool freeDelivery,
    const std::vector<std::string>& promotions
) {
    // Восстановление из снимка: значения записываются напрямую,
    // без ensurePending() и уведомлений наблюдателей.
    status_ = status;
    createdAt_ = createdAt;
    discountAmount_ = discountAmount;
    cashback_ = cashback;
    paidAmount_ = paidAmount;
    freeDelivery_ = freeDelivery;
    appliedPromotions_ = promotions;

    markModified();
}

void Order::setStatus(OrderStatus status) {
    if (status == status_) {
        return;
    }

    if (!isAllowedTransition(status_, status)) {
        throw std::logic_error("Недопустимый переход статуса заказа");
    }

    double eventAmount = 0.0;

    if (status == OrderStatus::Paid) {
        eventAmount = getTotalCost();
    } else if (
        status_ == OrderStatus::Paid &&
        status == OrderStatus::Cancelled
    ) {
        eventAmount = paidAmount_;
    }

    const OrderStatus oldStatus = status_;
    const auto eventTime = std::chrono::system_clock::now();

    if (status == OrderStatus::Paid) {
        paidAmount_ = eventAmount;
    }

    status_ = status;
    markModified();

    notifyObservers({
        id_,
        clientId_,
        oldStatus,
        status_,
        eventTime,
        eventAmount
    });
}

void Order::setDelivery(std::shared_ptr<DeliveryStrategy> delivery) {
    ensurePending();

    if (!delivery) {
        throw std::invalid_argument("Способ доставки не может быть пустым");
    }

    std::shared_ptr<DeliveryStrategy> previous = delivery_;
    delivery_ = std::move(delivery);
    markModified();

    bool available = false;

    try {
        available = delivery_->isAvailable(*this);
    } catch (...) {
        delivery_ = std::move(previous);
        markModified();
        throw;
    }

    if (!available) {
        delivery_ = std::move(previous);
        markModified();
        throw std::runtime_error("Выбранный способ доставки недоступен");
    }
}

void Order::addPriceDiscount(double amount) {
    ensurePending();

    if (!std::isfinite(amount) || amount < 0.0) {
        throw std::invalid_argument("Размер скидки должен быть неотрицательным числом");
    }

    const double remaining = std::max(
        0.0,
        getProductsTotal() - discountAmount_
    );

    const double appliedAmount = std::min(amount, remaining);
    discountAmount_ += appliedAmount;

    if (appliedAmount > 0.0) {
        markModified();
    }
}

void Order::addCashback(double amount) {
    ensurePending();

    if (!std::isfinite(amount) || amount < 0.0) {
        throw std::invalid_argument("Размер кэшбэка должен быть неотрицательным числом");
    }

    cashback_ += amount;

    if (amount > 0.0) {
        markModified();
    }
}

void Order::addPromotion(const std::string& promotion) {
    ensurePending();

    if (promotion.empty()) {
        throw std::invalid_argument("Название акции не может быть пустым");
    }

    if (!hasPromotion(promotion)) {
        appliedPromotions_.push_back(promotion);
        markModified();
    }
}

void Order::addGift(
    const lab2::Product& gift,
    const std::string& promotion
) {
    ensurePending();

    if (promotion.empty()) {
        throw std::invalid_argument("Название акции не может быть пустым");
    }

    if (hasPromotion(promotion)) {
        return;
    }

    if (gift.getUnitPrice() != 0.0) {
        throw std::invalid_argument("Цена подарка должна быть равна нулю");
    }

    products_.push_back(gift);

    try {
        appliedPromotions_.push_back(promotion);
    } catch (...) {
        products_.pop_back();
        throw;
    }

    markModified();
}

void Order::setFreeDelivery(bool value) {
    ensurePending();

    if (freeDelivery_ != value) {
        freeDelivery_ = value;
        markModified();
    }
}

Order& operator+(Order& order, const DiscountStrategy& discount) {
    discount.apply(order);
    return order;
}

Order& operator<<(DeliveryStrategy& delivery, Order& order) {
    std::unique_ptr<DeliveryStrategy> cloned = delivery.clone();

    if (!cloned) {
        throw std::logic_error("Не удалось скопировать стратегию доставки");
    }

    std::shared_ptr<DeliveryStrategy> owned(std::move(cloned));
    order.setDelivery(std::move(owned));

    return order;
}

std::ostream& operator<<(std::ostream& stream, const Order& order) {
    std::ostringstream output;

    output << "Заказ #" << order.getId() << '\n'
           << "Клиент: " << order.getClientId() << '\n'
           << "Регион: " << order.getRegion() << '\n'
           << "Статус: " << toString(order.getStatus()) << '\n';

    if (order.getDelivery()) {
        output << "Доставка: " << order.getDelivery()->getName() << '\n'
               << "Срок: " << order.getDelivery()->getEstimatedTime() << '\n';
    } else {
        output << "Доставка: не выбрана\n";
    }

    output << "Товары:\n";

    for (const lab2::Product& product : order.getProducts()) {
        output << "  "
               << product.getName()
               << " x"
               << product.getQuantity()
               << " — "
               << std::fixed
               << std::setprecision(2)
               << product.getTotalPrice()
               << " руб.\n";
    }

    output << "Вес: "
           << std::fixed
           << std::setprecision(2)
           << order.getTotalWeight()
           << " кг\n"
           << "Сумма товаров: "
           << order.getProductsTotal()
           << " руб.\n"
           << "Скидка: "
           << order.getDiscountAmount()
           << " руб.\n"
           << "Кэшбэк: "
           << order.getCashback()
           << " руб.\n";

    if (order.getDelivery()) {
        output << "Стоимость доставки: "
               << order.getDeliveryCost()
               << " руб.\n"
               << "Итого: "
               << order.getTotalCost()
               << " руб.\n";
    } else {
        output << "Итого без доставки: "
               << std::max(
                      0.0,
                      order.getProductsTotal() - order.getDiscountAmount()
                  )
               << " руб.\n";
    }

    if (!order.getAppliedPromotions().empty()) {
        output << "Акции: ";

        for (std::size_t i = 0; i < order.getAppliedPromotions().size(); ++i) {
            if (i > 0) {
                output << ", ";
            }

            output << order.getAppliedPromotions()[i];
        }

        output << '\n';
    }

    return stream << output.str();
}

bool operator==(const Order& left, const Order& right) noexcept {
    return left.getId() == right.getId();
}