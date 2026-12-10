#pragma once

#include "i_order_service.h"
#include "log_event.h"
#include "log_source.h"

#include <cstddef>
#include <memory>
#include <string>

class ILogger;

class ServiceLoggingProxy final : public IOrderService {
public:
    explicit ServiceLoggingProxy(std::shared_ptr<IOrderService> target);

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

    std::size_t getUniqueClientsCount() const override;

    // Сервисное логирование (роль из работы №2). Записи идут через
    // подсистему логирования работы №4: сменный приёмник и формат
    // применяются и к этим записям. Если приёмник не установлен
    // (демонстрации прежних работ) — сообщения печатаются в cout
    // в простом виде, прежнее поведение сохранено.
    // ВАЖНО: одна запись на событие — прокси не дублирует сообщения.
    static void log(
        LogSource source,
        const std::string& message,
        LogLevel level = LogLevel::Info
    );

    // Подключение приёмника работы №4 (вызывается один раз в main).
    static void setSink(ILogger* sink);

private:
    std::shared_ptr<IOrderService> target_;
};