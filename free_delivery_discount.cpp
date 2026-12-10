#include "free_delivery_discount.h"

#include "logging_proxy.h"
#include "order.h"

void FreeDeliveryDiscount::apply(Order& order) const {
    const std::string name = getName();

    if (order.hasPromotion(name)) {
        return;
    }

    order.setFreeDelivery(true);
    order.addPromotion(name);

    ServiceLoggingProxy::log(LogSource::Discount, name);
}

std::string FreeDeliveryDiscount::getName() const {
    return "Бесплатная доставка";
}