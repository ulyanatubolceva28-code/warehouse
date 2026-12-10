#include "input_chain.h"
#include "logger_proxy.h"
#include "log_event.h"
#include "shop_commands.h"
#include "shop_facade.h"
#include "logging_proxy.h"

#include <cctype>
#include <exception>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace {

std::string lowerCopy(const std::string& value) {
    std::string result = value;

    for (char& ch : result) {
        ch = static_cast<char>(
            std::tolower(static_cast<unsigned char>(ch))
        );
    }

    return result;
}

}

int main() {
    // Подсистема логирования (работа №4): прокси с сменным логгером
    // (console/file/null) и форматом (text/json/csv). По умолчанию —
    // консоль и текст. Фасад получает приёмник через shared_ptr<ILogger>.
    const auto logger = std::make_shared<LoggingProxy>();

    // Сервисные записи работ №2 (ServiceLoggingProxy::log) идут через тот же
    // приёмник: одна точка журналирования, дублирования нет.
    ServiceLoggingProxy::setSink(logger.get());

    // Фасад собирает систему: склады №1, сервис заказов №2 (менеджер +
    // логирующий прокси №2 ServiceLoggingProxy), доставки №2 под DeliveryProxy.
    ShopFacade facade(logger);

    // Цепочка обязанностей: товары → заказы → журнал → сохранение →
    // загрузка → информация → неизвестные.
    const auto productHandler = std::make_shared<ProductCommandHandler>(facade);
    const auto orderHandler = std::make_shared<OrderCommandHandler>(facade);
    const auto loggerHandler = std::make_shared<LoggerCommandHandler>(facade);
    const auto saveHandler = std::make_shared<SaveShopHandler>(facade);
    const auto loadHandler = std::make_shared<LoadShopHandler>(facade);
    const auto infoHandler = std::make_shared<InfoCommandHandler>(facade);
    const auto unknownHandler = std::make_shared<UnknownCommandHandler>();

    productHandler->setNext(orderHandler);
    orderHandler->setNext(loggerHandler);
    loggerHandler->setNext(saveHandler);
    saveHandler->setNext(loadHandler);
    loadHandler->setNext(infoHandler);
    infoHandler->setNext(unknownHandler);

    std::cout
        << "=== Интернет-магазин и склад: лабораторные работы №1–4 ===\n"
        << "Склад №1 + заказы/акции/доставка №2 + интеграция №3\n"
        << "(Facade, Mediator, Command, Chain) + гибкий журнал №4 (RAII,\n"
        << "Adapter: text/json/csv, Proxy: console/file/null на лету).\n\n"
        << facade.helpText() << '\n'
        << "Введите команду (или exit для выхода).\n";

    std::string line;

    while (true) {
        std::cout << "\n> " << std::flush;

        if (!std::getline(std::cin, line)) {
            std::cout << '\n';
            break;
        }

        // Пропускаем пустые строки и строки-комментарии.
        std::size_t firstChar = line.find_first_not_of(" \t\r\n");

        if (firstChar == std::string::npos || line[firstChar] == '#') {
            continue;
        }

        try {
            const std::vector<std::string> tokens = tokenizeInput(line);

            if (!tokens.empty()) {
                const std::string keyword = lowerCopy(tokens[0]);

                if (keyword == "exit" || keyword == "quit" || keyword == "q") {
                    std::cout << "Работа завершена.\n";
                    break;
                }

                // Действие пользователя — категория USER (работа №4).
                logger->log(LogEvent(
                    LogEvent::currentTimestamp(),
                    LogLevel::Info,
                    "USER",
                    line
                ));
            }

            productHandler->handle(tokens);
        } catch (const std::exception& exception) {
            // Понятная ошибка без частично выполненной операции;
            // ошибки — категория ERROR с уровнем ERROR (работа №4).
            std::cout << "Ошибка: " << exception.what() << '\n';

            logger->log(LogEvent(
                LogEvent::currentTimestamp(),
                LogLevel::Error,
                "ERROR",
                exception.what()
            ));
        }
    }

    return 0;
}
