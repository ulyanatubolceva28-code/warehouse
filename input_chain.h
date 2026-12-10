#pragma once

#include <memory>
#include <string>
#include <vector>

class ShopFacade;

// Разбор строки ввода с учётом двойных кавычек:
// create order "Покупатель" Москва 1:2 courier → 7 токенов.
// Незакрытая кавычка — ошибка ввода.
std::vector<std::string> tokenizeInput(const std::string& line);

// Паттерн «Цепочка обязанностей»: обработчик распознаёт свою группу
// команд, создаёт объект команды и выполняет её через фасад.
// Нераспознанный ввод передаётся следующему обработчику.
// Неверные аргументы распознанной команды НЕ передаются дальше —
// пользователь получает понятную ошибку без частично выполненной операции.
class InputHandler {
public:
    virtual ~InputHandler() = default;

    void setNext(std::shared_ptr<InputHandler> next);
    bool handle(const std::vector<std::string>& tokens);

protected:
    virtual bool tryHandle(const std::vector<std::string>& tokens) = 0;

    static std::string lower(const std::string& value);
    static int parseInt(const std::string& value, const std::string& argumentName);
    static double parseDouble(
        const std::string& value,
        const std::string& argumentName
    );
    static std::pair<int, int> parseLine(const std::string& value);

private:
    std::shared_ptr<InputHandler> next_;
};

// Группа товаров: add/change/transfer/remove/show products.
class ProductCommandHandler final : public InputHandler {
public:
    explicit ProductCommandHandler(ShopFacade& facade) : facade_(facade) {}

protected:
    bool tryHandle(const std::vector<std::string>& tokens) override;

private:
    ShopFacade& facade_;
};

// Группа заказов: create order, confirm payment, ship order,
// confirm delivery, cancel order, show orders/order.
class OrderCommandHandler final : public InputHandler {
public:
    explicit OrderCommandHandler(ShopFacade& facade) : facade_(facade) {}

protected:
    bool tryHandle(const std::vector<std::string>& tokens) override;

private:
    ShopFacade& facade_;
};

// Группа журнала (работа №4): set_logger <console|file|null>,
// set_format <text|json|csv>, show log settings.
class LoggerCommandHandler final : public InputHandler {
public:
    explicit LoggerCommandHandler(ShopFacade& facade) : facade_(facade) {}

protected:
    bool tryHandle(const std::vector<std::string>& tokens) override;

private:
    ShopFacade& facade_;
};

// Обработчик команды save <файл> (работа №5).
class SaveShopHandler final : public InputHandler {
public:
    explicit SaveShopHandler(ShopFacade& facade) : facade_(facade) {}

protected:
    bool tryHandle(const std::vector<std::string>& tokens) override;

private:
    ShopFacade& facade_;
};

// Обработчик команды load <файл> (работа №5).
class LoadShopHandler final : public InputHandler {
public:
    explicit LoadShopHandler(ShopFacade& facade) : facade_(facade) {}

protected:
    bool tryHandle(const std::vector<std::string>& tokens) override;

private:
    ShopFacade& facade_;
};

// Информационная группа: show statistics/settings, help, demo.
class InfoCommandHandler final : public InputHandler {
public:
    explicit InfoCommandHandler(ShopFacade& facade) : facade_(facade) {}

protected:
    bool tryHandle(const std::vector<std::string>& tokens) override;

private:
    ShopFacade& facade_;
};

// Терминальное звено: сюда попадает только нераспознанный ввод.
class UnknownCommandHandler final : public InputHandler {
protected:
    bool tryHandle(const std::vector<std::string>& tokens) override;
};
