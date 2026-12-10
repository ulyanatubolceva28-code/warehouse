#include "logging_proxy.h"

#include "i_logger.h"

#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

namespace {

// Приёмник подсистемы логирования работы №4 (см. main.cpp).
// nullptr → прежнее поведение: печать в cout в простом виде.
ILogger* logSink = nullptr;

const char* sourceLabel(LogSource source) {
    switch (source) {
        case LogSource::Order:
            return "ORDER";
        case LogSource::Delivery:
            return "DELIVERY";
        case LogSource::Discount:
            return "DISCOUNT";
        case LogSource::Manager:
            return "MANAGER";
        case LogSource::Save:
            return "SAVE";
        case LogSource::Load:
            return "LOAD";
    }

    return "GENERAL";
}

}

void ServiceLoggingProxy::setSink(ILogger* sink) {
    logSink = sink;
}

void ServiceLoggingProxy::log(
    LogSource source,
    const std::string& message,
    LogLevel level
) {
    if (logSink) {
        // Одна запись на событие: событие уходит в сменный приёмник.
        logSink->log(LogEvent(
            LogEvent::currentTimestamp(),
            level,
            sourceLabel(source),
            message
        ));

        return;
    }

    // Прежнее поведение (демонстрации работ №1–2 без подсистемы №4).
    const char* label = "GENERAL";

    switch (source) {
        case LogSource::Order:
            label = "ORDER";
            break;
        case LogSource::Delivery:
            label = "DELIVERY";
            break;
        case LogSource::Discount:
            label = "DISCOUNT";
            break;
        case LogSource::Manager:
            label = "MANAGER";
            break;
        case LogSource::Save:
            label = "SAVE";
            break;
        case LogSource::Load:
            label = "LOAD";
            break;
    }

    std::cout << '[' << label << "] " << message << '\n';
}

ServiceLoggingProxy::ServiceLoggingProxy(std::shared_ptr<IOrderService> target)
    : target_(std::move(target)) {
    if (!target_) {
        throw std::invalid_argument("Целевой объект прокси не может быть пустым");
    }
}

std::shared_ptr<Order> ServiceLoggingProxy::createOrder(
    const std::string& clientId,
    const std::string& region,
    const std::vector<lab2::Product>& products,
    std::shared_ptr<DeliveryStrategy> delivery
) {
        log(
            LogSource::Manager,
            "Запрос на создание заказа"
        );

        try {
            auto order = target_->createOrder(
                clientId,
                region,
                products,
                std::move(delivery)
            );

            // «Заказ #N создан» пишет сам OrderManager (источник ORDER),
            // здесь дубля нет — одно событие, одна запись.
            return order;
        } catch (const std::exception& exception) {
            log(
                LogSource::Manager,
                "Не удалось создать заказ: " + std::string(exception.what()),
                LogLevel::Error
            );
            throw;
        }
    }

double ServiceLoggingProxy::getTurnover(
    std::chrono::system_clock::time_point from,
    std::chrono::system_clock::time_point to
) const {
    log(LogSource::Manager, "Запрос оборота за период");
    return target_->getTurnover(from, to);
}

std::size_t ServiceLoggingProxy::getUniqueClientsCount() const {
    log(LogSource::Manager, "Запрос количества уникальных клиентов");
    return target_->getUniqueClientsCount();
}