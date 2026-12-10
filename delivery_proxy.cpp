#include "delivery_proxy.h"

#include "logging_proxy.h"
#include "order.h"
#include "region_validator.h"

#include <stdexcept>
#include <string>
#include <utility>

DeliveryProxy::DeliveryProxy(std::shared_ptr<DeliveryStrategy> realDelivery)
    : realDelivery_(std::move(realDelivery)) {
    if (!realDelivery_) {
        throw std::invalid_argument("Стратегия доставки не может быть пустой");
    }
}

std::unique_ptr<DeliveryStrategy> DeliveryProxy::clone() const {
    std::unique_ptr<DeliveryStrategy> clonedDelivery = realDelivery_->clone();
    std::shared_ptr<DeliveryStrategy> sharedClone(std::move(clonedDelivery));

    return std::make_unique<DeliveryProxy>(std::move(sharedClone));
}

DeliveryProxy::CacheEntry& DeliveryProxy::entryFor(const Order& order) const {
    const std::uint64_t cacheId = order.getCacheId();

    auto it = cache_.find(cacheId);

    if (it == cache_.end()) {
        if (cache_.size() >= CacheLimit) {
            cache_.clear();
        }

        it = cache_.emplace(cacheId, CacheEntry{}).first;
    }

    CacheEntry& entry = it->second;

    if (entry.revision != order.getRevision()) {
        entry = CacheEntry{};
        entry.revision = order.getRevision();
    }

    return entry;
}

bool DeliveryProxy::ensureAvailable(const Order& order) const {
    CacheEntry& entry = entryFor(order);

    if (entry.availabilityKnown) {
        return entry.available;
    }

    bool available = false;

    if (!RegionValidator::isSupportedRegion(order.getRegion())) {
        ServiceLoggingProxy::log(
            LogSource::Delivery,
            "Доставка отклонена: регион не поддерживается"
        );
    } else if (order.getTotalWeight() > realDelivery_->getMaxWeight()) {
        ServiceLoggingProxy::log(
            LogSource::Delivery,
            "Доставка отклонена: превышен допустимый вес"
        );
    } else {
        available = realDelivery_->isAvailable(order);

        ServiceLoggingProxy::log(
            LogSource::Delivery,
            available
                ? "Доставка доступна"
                : "Выбранная служба не доставляет в этот регион или не принимает такой вес"
        );
    }

    entry.availabilityKnown = true;
    entry.available = available;

    return available;
}

double DeliveryProxy::getCost(const Order& order) const {
    if (!ensureAvailable(order)) {
        throw std::runtime_error("Выбранный способ доставки недоступен");
    }

    CacheEntry& entry = entryFor(order);

    if (entry.costKnown) {
        ServiceLoggingProxy::log(
            LogSource::Delivery,
            "Стоимость доставки получена из кэша"
        );
        return entry.cost;
    }

    const double cost = realDelivery_->getCost(order);

    entry.costKnown = true;
    entry.cost = cost;

    ServiceLoggingProxy::log(
        LogSource::Delivery,
        "Стоимость доставки рассчитана: " + std::to_string(cost) + " руб."
    );

    return cost;
}

std::string DeliveryProxy::getEstimatedTime() const {
    return realDelivery_->getEstimatedTime();
}

bool DeliveryProxy::isAvailable(const Order& order) const {
    return ensureAvailable(order);
}

double DeliveryProxy::getMaxWeight() const {
    return realDelivery_->getMaxWeight();
}

std::string DeliveryProxy::getName() const {
    return realDelivery_->getName();
}