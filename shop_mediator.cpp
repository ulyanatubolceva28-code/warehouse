#include "shop_mediator.h"

#include "cashback_discount.h"
#include "catalog_adapter.h"
#include "courier_delivery.h"
#include "delivery_proxy.h"
#include "free_delivery_discount.h"
#include "gift_discount.h"
#include "i_logger.h"
#include "i_order_service.h"
#include "log_event.h"
#include "logging_proxy.h"
#include <algorithm>
#include <chrono>
#include <cstdint>

#include "order.h"
#include "order_manager.h"
#include "products.h"
#include "order_product.h"
#include "order_status.h"
#include "percent_discount.h"
#include "pickup_delivery.h"
#include "post_delivery.h"
#include "product_type.h"
#include "region_validator.h"

#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <utility>

ShopMediator::ShopMediator(
    std::string mainWarehouseName,
    std::string branchWarehouseName,
    std::size_t maxActiveOrders,
    std::shared_ptr<ILogger> logger
)
    : mainWarehouse_(std::move(mainWarehouseName), 10),
      branchWarehouse_(std::move(branchWarehouseName), 5),
      manager_(std::make_shared<OrderManager>(maxActiveOrders)),
      logger_(std::move(logger)) {
    service_ = std::make_shared<ServiceLoggingProxy>(manager_);

    // Существующие стратегии доставки №2, обёрнутые в кеширующий прокси №2.
    deliveries_["courier"] = std::make_shared<DeliveryProxy>(
        std::make_shared<CourierDelivery>()
    );
    deliveries_["pickup"] = std::make_shared<DeliveryProxy>(
        std::make_shared<PickupDelivery>()
    );
    deliveries_["post"] = std::make_shared<DeliveryProxy>(
        std::make_shared<PostDelivery>()
    );
}

void ShopMediator::writeLog(const std::string& source, const std::string& message) {
    if (!logger_) {
        return;
    }

    logger_->log(LogEvent(
        LogEvent::currentTimestamp(),
        LogLevel::Info,
        source,
        message
    ));
}

// --- Вспомогательные операции ---

std::string ShopMediator::mainWarehouseName() const {
    return mainWarehouse_.getName();
}

Warehouse& ShopMediator::warehouseByName(const std::string& name) {
    if (name == mainWarehouse_.getName()) {
        return mainWarehouse_;
    }

    if (name == branchWarehouse_.getName()) {
        return branchWarehouse_;
    }

    throw std::invalid_argument(
        "Неизвестный склад '" + name +
        "'. Доступные склады: " + mainWarehouse_.getName() +
        ", " + branchWarehouse_.getName()
    );
}

Warehouse* ShopMediator::findProductWarehouse(int productId) {
    if (mainWarehouse_.findById(productId)) {
        return &mainWarehouse_;
    }

    if (branchWarehouse_.findById(productId)) {
        return &branchWarehouse_;
    }

    return nullptr;
}

Product& ShopMediator::requireProduct(int productId) {
    Warehouse* source = findProductWarehouse(productId);

    if (!source) {
        throw std::out_of_range(
            "Позиция с ID " + std::to_string(productId) +
            " не найдена ни на одном складе"
        );
    }

    return *source->findById(productId);
}

std::shared_ptr<Order> ShopMediator::requireOrder(int orderId) const {
    std::shared_ptr<Order> order = manager_->findOrder(orderId);

    if (!order) {
        throw std::out_of_range(
            "Заказ с ID " + std::to_string(orderId) + " не найден"
        );
    }

    return order;
}

std::shared_ptr<DeliveryStrategy> ShopMediator::requireDelivery(
    const std::string& name
) const {
    const auto it = deliveries_.find(name);

    if (it == deliveries_.end()) {
        throw std::invalid_argument(
            "Неизвестный способ доставки '" + name +
            "'. Доступны: courier, pickup, post"
        );
    }

    return it->second;
}

double ShopMediator::totalCostSafe(const Order& order) const {
    try {
        return order.getTotalCost();
    } catch (const std::exception&) {
        return 0.0;
    }
}

// --- Товары (склад №1) ---

int ShopMediator::addProduct(
    const std::string& typeName,
    const std::string& name,
    double price,
    int quantity
) {
    if (name.empty()) {
        throw std::invalid_argument("Название товара не может быть пустым");
    }

    if (quantity <= 0) {
        throw std::invalid_argument(
            "Начальный остаток должен быть положительным числом"
        );
    }

    std::string category;
    double unitWeight = 0.0;

    std::unique_ptr<Product> product = createCatalogProduct(
        typeName,
        name,
        price,
        quantity,
        category,
        unitWeight
    );

    if (!product) {
        throw std::invalid_argument(
            "Неизвестный тип товара '" + typeName +
            "'. Доступные типы: Smartphone, Laptop, TShirt, Jacket, Milk, Bread"
        );
    }

    const int id = product->getId();

    mainWarehouse_.addProduct(std::move(product));

    std::cout
        << "Позиция #" << id << " '" << name << "' создана фабрикой №1 ("
        << category << ", масса единицы " << unitWeight << " кг) и добавлена на склад '"
        << mainWarehouseName() << "'\n";

    // Операция склада — категория WAREHOUSE (работа №4).
    // Масса единицы известна до перемещения product — она выведена выше.
    writeLog(
        "WAREHOUSE",
        "склад '" + mainWarehouseName() + "': принята позиция '" + name +
        "' в количестве " + std::to_string(quantity) + " шт. (тип " + typeName + ")"
    );

    return id;
}

void ShopMediator::changePrice(int productId, double newPrice) {
    Product& item = requireProduct(productId);

    const double oldPrice = item.getPrice();

    item.setPrice(newPrice);

    std::cout
        << "Каталоговая цена позиции #" << productId << " '" << item.getName()
        << "' изменена на " << std::fixed << std::setprecision(2) << newPrice
        << " руб. Заказы сохраняют зафиксированную цену строки (снимок).\n";

    // Изменение цены — категория PRICE: старая → новая (работа №4).
    std::ostringstream message;
    message << "Позиция #" << productId << " '" << item.getName()
            << "': цена " << std::fixed << std::setprecision(2)
            << oldPrice << " -> " << newPrice;

    writeLog("PRICE", message.str());
}

void ShopMediator::changeQuantity(int productId, int delta) {
    Product& item = requireProduct(productId);

    const int oldQuantity = item.getQuantity();
    const int newQuantity = oldQuantity + delta;

    if (newQuantity < 0) {
        throw std::runtime_error(
            "Недостаточно остатка позиции '" + item.getName() +
            "' (ID " + std::to_string(productId) + "): доступно " +
            std::to_string(oldQuantity) + ", дельта " + std::to_string(delta)
        );
    }

    item.setQuantity(newQuantity);

    std::cout
        << "Остаток позиции #" << productId << " '" << item.getName()
        << "' изменён: " << oldQuantity << " -> " << newQuantity << "\n";

    std::ostringstream message;
    message << "склад '" << findProductWarehouse(productId)->getName()
            << "': остаток позиции '" << item.getName() << "' (ID "
            << productId << ") изменён: " << oldQuantity << " -> " << newQuantity;

    writeLog("WAREHOUSE", message.str());
}

void ShopMediator::removeProduct(int productId) {
    const auto ordersIt = activeOrderIdsByProduct_.find(productId);

    if (ordersIt != activeOrderIdsByProduct_.end() && !ordersIt->second.empty()) {
        std::string orderIds;

        for (const int orderId : ordersIt->second) {
            if (!orderIds.empty()) {
                orderIds += ", ";
            }

            orderIds += "#" + std::to_string(orderId);
        }

        throw std::runtime_error(
            "Нельзя удалить позицию #" + std::to_string(productId) +
            ": она числится в активных заказах " + orderIds
        );
    }

    Warehouse* source = findProductWarehouse(productId);

    if (!source) {
        throw std::out_of_range(
            "Позиция с ID " + std::to_string(productId) +
            " не найдена ни на одном складе"
        );
    }

    const std::string itemName = source->findById(productId)->getName();
    source->removeById(productId);

    std::cout
        << "Позиция #" << productId << " '" << itemName
        << "' удалена со склада '" << source->getName() << "'\n";

    std::ostringstream message;
    message << "склад '" << source->getName() << "': снята позиция '"
            << itemName << "' (ID " << productId << ")";

    writeLog("WAREHOUSE", message.str());
}

void ShopMediator::transferProduct(
    int productId,
    const std::string& fromWarehouse,
    const std::string& toWarehouse
) {
    // Контракт переноса из работы №1: extractById → addProduct,
    // ID и остаток сохраняются, снимки заказов не разрушаются.
    Warehouse& from = warehouseByName(fromWarehouse);
    Warehouse& to = warehouseByName(toWarehouse);

    from.transferProduct(productId, to);

    std::cout
        << "Позиция #" << productId << " перенесена со склада '"
        << from.getName() << "' на склад '" << to.getName()
        << "' (ID и остаток сохранены)\n";

    std::ostringstream message;
    message << "склады: позиция #" << productId << " перемещена из '"
            << from.getName() << "' в '" << to.getName() << "'";

    writeLog("WAREHOUSE", message.str());
}

void ShopMediator::printCatalog() const {
    mainWarehouse_.printAll();
    branchWarehouse_.printAll();
}

// --- Заказы (координация склада №1 и сервиса №2) ---

std::shared_ptr<Order> ShopMediator::createOrder(
    const std::string& clientId,
    const std::string& region,
    const std::vector<std::pair<int, int>>& lines,
    const std::string& deliveryName
) {
    if (clientId.empty()) {
        throw std::invalid_argument("Имя клиента не может быть пустым");
    }

    if (region.empty()) {
        throw std::invalid_argument("Регион не может быть пустым");
    }

    if (lines.empty()) {
        throw std::invalid_argument("В заказе должна быть хотя бы одна строка");
    }

    std::shared_ptr<DeliveryStrategy> delivery = requireDelivery(deliveryName);

    // 1. Проверяем все строки ДО любых изменений (атомарность):
    //    недостаток любой позиции отклоняет заказ целиком.
    std::vector<DraftLine> drafts;
    drafts.reserve(lines.size());

    for (const std::pair<int, int>& line : lines) {
        const int productId = line.first;
        const int quantity = line.second;

        if (quantity <= 0) {
            throw std::invalid_argument(
                "Количество в строке заказа должно быть больше нуля (позиция #" +
                std::to_string(productId) + ", заказано " +
                std::to_string(quantity) + ")"
            );
        }

        Warehouse* source = findProductWarehouse(productId);

        if (!source) {
            throw std::out_of_range(
                "Позиция с ID " + std::to_string(productId) +
                " не найдена ни на одном складе"
            );
        }

        Product* item = source->findById(productId);

        if (item->getQuantity() < quantity) {
            throw std::runtime_error(
                "Недостаточно остатка позиции '" + item->getName() +
                "' (ID " + std::to_string(productId) + "): доступно " +
                std::to_string(item->getQuantity()) + ", заказано " +
                std::to_string(quantity)
            );
        }

        drafts.push_back({item, source, quantity});
    }

    // 2. Резервируем количество: списываем со складов (схема
    //    «списать при создании — компенсировать при отмене»).
    //    Проверки выше гарантируют, что списание не нарушит инварианты.
    for (const DraftLine& draft : drafts) {
        draft.source->adjustQuantity(draft.item->getId(), -draft.quantity);
    }

    // 3–4. Снимки строк, резервы-данные и регистрация заказа в сервисе №2.
    //      Любой сбой до успешного создания заказа компенсируется
    //      восстановлением списанных остатков — частичных изменений нет.
    //      Данные резервов готовятся до обращения к сервису, чтобы шаг
    //      регистрации после создания заказа сводился к одной вставке.
    std::vector<lab2::Product> snapshots;
    std::vector<Reservation> preparedReservations;
    std::shared_ptr<Order> order;

    try {
        snapshots.reserve(drafts.size());

        for (const DraftLine& draft : drafts) {
            snapshots.emplace_back(
                draft.item->getName(),
                draft.item->getCategory(),
                draft.item->getWeight(),
                draft.item->getPrice(),
                draft.quantity
            );

            snapshots.back().setProductId(draft.item->getId());
        }

        preparedReservations.reserve(drafts.size());

        for (const DraftLine& draft : drafts) {
            preparedReservations.push_back({draft.item->getId(), draft.quantity});
        }

        order = service_->createOrder(clientId, region, snapshots, delivery);
    } catch (...) {
        // Компенсация: заказ не создан — возвращаем списанные остатки.
        restoreStock(drafts);
        throw;
    }

    // 5. Фиксируем связи «заказ — позиции каталога». Если реестр
    //    заполнить не удалось (частичное состояние откатывается внутри
    //    registerReservations), заказ отменяется — переход pending ->
    //    cancelled допустим и не меняет оборот — и остатки возвращаются:
    //    в менеджере не остаётся «осиротевших» заказов без резервов.
    try {
        registerReservations(order->getId(), std::move(preparedReservations));
    } catch (...) {
        try {
            order->setStatus(OrderStatus::Cancelled);
        } catch (...) {
            ServiceLoggingProxy::log(
                LogSource::Manager,
                "Заказ #" + std::to_string(order->getId()) +
                    ": не удалось отменить после сбоя регистрации резервов",
                LogLevel::Error
            );
        }

        restoreStock(drafts);
        throw;
    }

    // Резервирование — операция склада (категория WAREHOUSE, работа №4).
    for (const DraftLine& draft : drafts) {
        std::ostringstream message;
        message << "склад '" << draft.source->getName() << "': списано "
                << draft.quantity << " шт. позиции '"
                << draft.item->getName() << "' (ID " << draft.item->getId()
                << ") в резерв заказа #" << order->getId();

        writeLog("WAREHOUSE", message.str());
    }

    return order;
}

void ShopMediator::restoreStock(const std::vector<DraftLine>& drafts) noexcept {
    for (const DraftLine& draft : drafts) {
        try {
            // Возвращаем ровно то, что списали: инварианты не нарушаются.
            draft.source->adjustQuantity(draft.item->getId(), draft.quantity);
        } catch (const std::exception& exception) {
            // Восстановление не должно сбоить; если всё же сбоило —
            // фиксируем в журнале, чтобы рассогласование было видимым.
            ServiceLoggingProxy::log(
                LogSource::Manager,
                "Не удалось восстановить остаток позиции #" +
                    std::to_string(draft.item->getId()) + ": " +
                    exception.what()
            );
        }
    }
}

void ShopMediator::registerReservations(
    int orderId,
    std::vector<Reservation>&& prepared
) {
    std::vector<Reservation> stored;
    stored.reserve(prepared.size());

    try {
        for (const Reservation& reservation : prepared) {
            stored.push_back(reservation);
            activeOrderIdsByProduct_[reservation.productId].insert(orderId);
        }
    } catch (...) {
        // Откат частично зарегистрированных связей — шаг атомарен:
        // после него реестр либо заполнен целиком, либо не тронут.
        for (const Reservation& reservation : stored) {
            const auto ordersIt =
                activeOrderIdsByProduct_.find(reservation.productId);

            if (ordersIt != activeOrderIdsByProduct_.end()) {
                ordersIt->second.erase(orderId);

                if (ordersIt->second.empty()) {
                    activeOrderIdsByProduct_.erase(ordersIt);
                }
            }
        }

        throw;
    }

    reservationsByOrder_[orderId] = std::move(stored);
}

void ShopMediator::releaseReservations(int orderId) {
    const auto reservationsIt = reservationsByOrder_.find(orderId);

    if (reservationsIt == reservationsByOrder_.end()) {
        return;
    }

    for (const Reservation& reservation : reservationsIt->second) {
        const auto ordersIt = activeOrderIdsByProduct_.find(reservation.productId);

        if (ordersIt != activeOrderIdsByProduct_.end()) {
            ordersIt->second.erase(orderId);

            if (ordersIt->second.empty()) {
                activeOrderIdsByProduct_.erase(ordersIt);
            }
        }
    }

    reservationsByOrder_.erase(reservationsIt);
}

std::string ShopMediator::applyPromotion(
    int orderId,
    const std::string& promoName
) {
    std::shared_ptr<Order> order = requireOrder(orderId);

    // Явная проверка на уровне посредника: сообщение информативнее,
    // чем общий guard Order::ensurePending («изменять заказ можно только
    // в статусе pending»), и состав заказа после оплаты не меняется.
    if (order->getStatus() != OrderStatus::Pending) {
        throw std::logic_error(
            "Акции применяются только к заказу в статусе pending (текущий: " +
            toString(order->getStatus()) +
            "); после оплаты состав и условия заказа не меняются"
        );
    }

    // Существующие стратегии акций №2, применяемые через прежний
    // оператор + к заказу (двойная проверка внутри Order сохраняется).
    if (promoName == "percent") {
        PercentDiscount discount;
        *order + discount;
    } else if (promoName == "cashback") {
        CashbackDiscount discount;
        *order + discount;
    } else if (promoName == "gift") {
        GiftDiscount discount;
        *order + discount;
    } else if (promoName == "freedelivery") {
        FreeDeliveryDiscount discount;
        *order + discount;
    } else {
        throw std::invalid_argument(
            "Неизвестная акция '" + promoName +
            "'. Доступны: percent, cashback, gift, freedelivery"
        );
    }

    std::ostringstream message;
    message << "Акция '" << promoName << "' учтена в заказе #" << orderId
            << ". Итого к оплате: " << std::fixed << std::setprecision(2)
            << totalCostSafe(*order) << " руб.";

    return message.str();
}

std::string ShopMediator::confirmPayment(int orderId) {
    std::shared_ptr<Order> order = requireOrder(orderId);

    if (order->getStatus() == OrderStatus::Paid) {
        // Идемпотентность: повторная оплата не удваивает оборот.
        return "Заказ #" + std::to_string(orderId) +
               " уже оплачен — повторная оплата пропущена, оборот не изменился";
    }

    if (order->getStatus() != OrderStatus::Pending) {
        throw std::logic_error(
            "Оплатить можно только заказ в статусе pending (текущий: " +
            toString(order->getStatus()) + ")"
        );
    }

    order->setStatus(OrderStatus::Paid);

    std::ostringstream message;
    message << "Заказ #" << orderId << " оплачен. В оборот учтено "
            << std::fixed << std::setprecision(2)
            << totalCostSafe(*order) << " руб.";

    return message.str();
}

std::string ShopMediator::shipOrder(int orderId) {
    std::shared_ptr<Order> order = requireOrder(orderId);

    if (order->getStatus() == OrderStatus::Shipped) {
        return "Заказ #" + std::to_string(orderId) + " уже отправлен";
    }

    if (order->getStatus() != OrderStatus::Paid) {
        throw std::logic_error(
            "Отправить можно только оплаченный заказ (текущий: " +
            toString(order->getStatus()) + ")"
        );
    }

    // Проверка доступности доставки через прежний прокси №2 ДО изменения
    // статуса: отказ не переводит заказ в shipped и не теряет резерв.
    const std::shared_ptr<DeliveryStrategy>& delivery = order->getDelivery();

    if (!delivery || !delivery->isAvailable(*order)) {
        throw std::runtime_error(
            "Доставка '" + (delivery ? delivery->getName() : "не выбрана") +
            "' недоступна для заказа #" + std::to_string(orderId) +
            " — отправка отклонена, заказ остаётся оплаченным"
        );
    }

    order->setStatus(OrderStatus::Shipped);

    return "Заказ #" + std::to_string(orderId) + " отправлен (" +
           delivery->getName() + ", срок " + delivery->getEstimatedTime() + ")";
}

std::string ShopMediator::confirmDelivery(int orderId) {
    std::shared_ptr<Order> order = requireOrder(orderId);

    if (order->getStatus() == OrderStatus::Delivered) {
        return "Заказ #" + std::to_string(orderId) + " уже доставлен";
    }

    if (order->getStatus() != OrderStatus::Shipped) {
        throw std::logic_error(
            "Подтвердить доставку можно только для отправленного заказа (текущий: " +
            toString(order->getStatus()) + ")"
        );
    }

    order->setStatus(OrderStatus::Delivered);
    releaseReservations(orderId);

    return "Заказ #" + std::to_string(orderId) + " доставлен получателю";
}

std::string ShopMediator::cancelOrder(int orderId) {
    std::shared_ptr<Order> order = requireOrder(orderId);

    if (order->getStatus() == OrderStatus::Cancelled) {
        // Гвард: остатки восстанавливаются ровно один раз.
        return "Заказ #" + std::to_string(orderId) +
               " уже отменён — повторная компенсация остатков не выполняется";
    }

    if (
        order->getStatus() == OrderStatus::Shipped ||
        order->getStatus() == OrderStatus::Delivered
    ) {
        throw std::logic_error(
            "Отменить можно только заказ до отправки (текущий: " +
            toString(order->getStatus()) + ")"
        );
    }

    const bool wasPaid = order->getStatus() == OrderStatus::Paid;

    // Менеджер №2 обработает отмену: уберёт заказ из активных, а при
    // оплаченной отмене вычтет сумму из оборота (модель возврата).
    order->setStatus(OrderStatus::Cancelled);

    // Восстанавливаем доступные остатки ровно один раз.
    const auto reservationsIt = reservationsByOrder_.find(orderId);

    if (reservationsIt != reservationsByOrder_.end()) {
        for (const Reservation& reservation : reservationsIt->second) {
            Warehouse* source = findProductWarehouse(reservation.productId);

            if (source) {
                source->adjustQuantity(
                    reservation.productId,
                    reservation.quantity
                );
            }
        }
    }

    releaseReservations(orderId);

    std::string message =
        "Заказ #" + std::to_string(orderId) + " отменён до отправки, остатки восстановлены";

    if (wasPaid) {
        message += "; оплаченная сумма возвращена (оборот скорректирован)";

        // Возврат денег — событие уровня ALERT (работа №4).
        std::ostringstream alert;
        alert << "заказ #" << orderId << " отменён ПОСЛЕ оплаты — возврат "
              << totalCostSafe(*order) << " руб. клиенту '" << order->getClientId() << "'";

        if (logger_) {
            logger_->log(LogEvent(
                LogEvent::currentTimestamp(),
                LogLevel::Alert,
                "ORDER",
                alert.str()
            ));
        }
    }

    return message;
}

// --- Отчёты ---

void ShopMediator::printOrders() const {
    const std::vector<std::shared_ptr<Order>>& orders = manager_->getOrders();

    if (orders.empty()) {
        std::cout << "Заказов пока нет\n";
        return;
    }

    std::cout << "=== Заказы (" << orders.size() << ") ===\n";

    for (const std::shared_ptr<Order>& order : orders) {
        std::cout
            << "  Заказ #" << order->getId()
            << " | клиент: " << order->getClientId()
            << " | регион: " << order->getRegion()
            << " | статус: " << toString(order->getStatus())
            << " | строк: " << order->getProducts().size()
            << " | сумма: " << std::fixed << std::setprecision(2)
            << totalCostSafe(*order) << " руб.\n";
    }
}

void ShopMediator::printOrder(int orderId) const {
    std::shared_ptr<Order> order = requireOrder(orderId);
    std::cout << *order;
}

void ShopMediator::printStatistics() const {
    std::cout << "=== Статистика ===\n";

    std::cout
        << "Склады:\n"
        << "  '" << mainWarehouse_.getName() << "': позиций "
        << mainWarehouse_.size() << "/" << mainWarehouse_.capacity() << "\n"
        << "  '" << branchWarehouse_.getName() << "': позиций "
        << branchWarehouse_.size() << "/" << branchWarehouse_.capacity() << "\n";

    std::cout
        << "Заказы: всего " << manager_->getOrderCount() << "\n"
        << "  pending: " << manager_->getStatusCount(OrderStatus::Pending)
        << ", paid: " << manager_->getStatusCount(OrderStatus::Paid)
        << ", shipped: " << manager_->getStatusCount(OrderStatus::Shipped)
        << ", delivered: " << manager_->getStatusCount(OrderStatus::Delivered)
        << ", cancelled: " << manager_->getStatusCount(OrderStatus::Cancelled)
        << "\n";

    std::cout
        << "Оборот (оплаченные минус возвраты): "
        << std::fixed << std::setprecision(2)
        << manager_->getTotalTurnover() << " руб.\n"
        << "Уникальных клиентов: "
        << manager_->getUniqueClientsCount() << "\n";

    std::cout
        << "Типов товаров в пуле легковеса №2: "
        << ProductType::poolSize() << "\n";
}

void ShopMediator::printSettings() const {
    std::cout << "=== Настройки системы ===\n";

    std::cout
        << "Склады: '" << mainWarehouse_.getName()
        << "' (вместимость " << mainWarehouse_.capacity()
        << "), '" << branchWarehouse_.getName()
        << "' (вместимость " << branchWarehouse_.capacity() << ")\n";

    std::cout
        << "Лимит активных заказов на клиента: "
        << manager_->getMaxActiveOrders() << "\n";

    std::cout << "Способы доставки: courier, pickup, post\n";

    std::cout << "Поддерживаемые регионы: ";

    const std::vector<std::string> regions =
        RegionValidator::getSupportedRegions();

    for (std::size_t i = 0; i < regions.size(); ++i) {
        if (i > 0) {
            std::cout << ", ";
        }

        std::cout << regions[i];
    }

    std::cout << "\n";
}

// --- Снимки состояния (Memento, работа №5) ---

namespace {

std::string typeNameOfProduct(const Product& item) {
    // Тип товара не хранится в объекте (№1) — определяется по классу.
    if (dynamic_cast<const Smartphone*>(&item)) return "Smartphone";
    if (dynamic_cast<const Laptop*>(&item)) return "Laptop";
    if (dynamic_cast<const TShirt*>(&item)) return "TShirt";
    if (dynamic_cast<const Jacket*>(&item)) return "Jacket";
    if (dynamic_cast<const Milk*>(&item)) return "Milk";
    if (dynamic_cast<const Bread*>(&item)) return "Bread";

    throw std::runtime_error(
        "Неизвестный класс товара '" + item.getName() +
        "' — состояние не может быть сохранено"
    );
}

std::string deliveryKeyOf(const DeliveryStrategy& delivery) {
    const std::string& name = delivery.getName();

    if (name == "Курьерская доставка") return "courier";
    if (name == "Самовывоз") return "pickup";
    if (name == "Почта") return "post";

    throw std::runtime_error(
        "Неизвестная стратегия доставки '" + name +
        "' — состояние не может быть сохранено"
    );
}

OrderStatus statusFromString(const std::string& status) {
    if (status == "pending") return OrderStatus::Pending;
    if (status == "paid") return OrderStatus::Paid;
    if (status == "shipped") return OrderStatus::Shipped;
    if (status == "delivered") return OrderStatus::Delivered;
    if (status == "cancelled") return OrderStatus::Cancelled;

    throw std::runtime_error("Файл сохранения повреждён: неизвестный статус '" + status + "'");
}

std::int64_t epochOf(std::chrono::system_clock::time_point moment) {
    return std::chrono::duration_cast<std::chrono::seconds>(
        moment.time_since_epoch()
    ).count();
}

std::chrono::system_clock::time_point momentOf(std::int64_t epoch) {
    return std::chrono::system_clock::time_point(std::chrono::seconds(epoch));
}

}

ShopMemento ShopMediator::createMemento() const {
    ShopMemento memento;

    // Категория «Настройки магазина».
    memento.shopSettings.maxActiveOrders = manager_->getMaxActiveOrders();
    memento.shopSettings.mainWarehouseName = mainWarehouse_.getName();
    memento.shopSettings.mainWarehouseCapacity = mainWarehouse_.capacity();
    memento.shopSettings.branchWarehouseName = branchWarehouse_.getName();
    memento.shopSettings.branchWarehouseCapacity = branchWarehouse_.capacity();
    memento.shopSettings.defaultDeliveryKey = "courier";

    // Категории «Каталог товаров» и «Складские остатки».
    const Warehouse* warehouses[] = {&mainWarehouse_, &branchWarehouse_};

    for (const Warehouse* warehouse : warehouses) {
        for (const auto& item : *warehouse) {
            ProductData product;
            product.id = item.getId();
            product.typeName = typeNameOfProduct(item);
            product.category = item.getCategory();
            product.name = item.getName();
            product.price = item.getPrice();
            product.weight = item.getWeight();
            product.quantity = item.getQuantity();

            memento.productsData.push_back(product);

            memento.warehouseStock.push_back(WarehouseStockData{
                warehouse->getName(),
                product.id,
                product.quantity
            });
        }
    }

    // Категории «Заказы» и «Активные акции/скидки».
    for (const std::shared_ptr<Order>& order : manager_->getOrders()) {
        OrderData data;
        data.id = order->getId();
        data.clientId = order->getClientId();
        data.region = order->getRegion();
        data.status = toString(order->getStatus());
        data.deliveryKey = deliveryKeyOf(*order->getDelivery());
        data.createdAtEpoch = epochOf(order->getCreatedAt());
        data.discountAmount = order->getDiscountAmount();
        data.cashback = order->getCashback();
        data.paidAmount = order->getPaidAmount();
        data.freeDelivery = order->isFreeDelivery();

        for (const lab2::Product& item : order->getProducts()) {
            data.items.push_back(OrderItemData{
                item.getProductId(),
                item.getQuantity(),
                item.getUnitPrice(),
                item.getUnitWeight()
            });
        }

        data.appliedDiscounts = order->getAppliedPromotions();

        memento.ordersData.push_back(std::move(data));
    }

    // Оборот: записи Observer-событий.
    for (const OrderManager::TurnoverEntry& entry : manager_->getTurnoverEntries()) {
        memento.turnoverData.push_back(TurnoverData{
            epochOf(entry.occurredAt),
            entry.amount
        });
    }

    return memento;
}

void ShopMediator::restoreMemento(const ShopMemento& memento) {
    // Все данные строятся локально и только при успехе подменяют
    // рабочее состояние: ошибка снимка не оставляет частичную загрузку.
    Warehouse newMain(
        memento.shopSettings.mainWarehouseName,
        memento.shopSettings.mainWarehouseCapacity
    );
    Warehouse newBranch(
        memento.shopSettings.branchWarehouseName,
        memento.shopSettings.branchWarehouseCapacity
    );

    // Каталог и складские остатки.
    std::unordered_map<int, ProductData> productById;

    for (const WarehouseStockData& stock : memento.warehouseStock) {
        Warehouse* target = nullptr;

        if (stock.warehouseName == newMain.getName()) {
            target = &newMain;
        } else if (stock.warehouseName == newBranch.getName()) {
            target = &newBranch;
        } else {
            throw std::runtime_error(
                "Файл сохранения повреждён: неизвестный склад '" +
                stock.warehouseName + "'"
            );
        }

        const auto dataIt = std::find_if(
            memento.productsData.begin(),
            memento.productsData.end(),
            [&stock](const ProductData& data) {
                return data.id == stock.productId;
            }
        );

        if (dataIt == memento.productsData.end()) {
            throw std::runtime_error(
                "Файл сохранения повреждён: остаток ссылается на позицию #" +
                std::to_string(stock.productId) + ", которой нет в каталоге"
            );
        }

        std::string category;
        double unitWeight = 0.0;

        auto product = createCatalogProductWithId(
            dataIt->typeName,
            dataIt->name,
            dataIt->price,
            stock.quantity,
            dataIt->id,
            category,
            unitWeight
        );

        if (!product) {
            throw std::runtime_error(
                "Файл сохранения повреждён: неизвестный тип товара '" +
                dataIt->typeName + "'"
            );
        }

        target->addProduct(std::move(product));
        productById[dataIt->id] = *dataIt;
    }

    // Заказы: снимки строк, доставка, статус и скидки из снимка.
    auto newManager = std::make_shared<OrderManager>(
        memento.shopSettings.maxActiveOrders
    );

    int maxOrderId = 0;

    for (const OrderData& orderData : memento.ordersData) {
        maxOrderId = std::max(maxOrderId, orderData.id);
    }

    OrderManager::seedOrderIdCounter(maxOrderId);

    for (const OrderData& orderData : memento.ordersData) {
        std::vector<lab2::Product> snapshot;

        for (const OrderItemData& item : orderData.items) {
            const auto dataIt = productById.find(item.productId);

            if (dataIt == productById.end()) {
                throw std::runtime_error(
                    "Файл сохранения повреждён: заказ #" +
                    std::to_string(orderData.id) + " ссылается на позицию #" +
                    std::to_string(item.productId) + ", которой нет в каталоге"
                );
            }

            snapshot.emplace_back(
                dataIt->second.name,
                dataIt->second.category,
                item.weightAtOrder,
                item.priceAtOrder,
                item.quantity
            );

            snapshot.back().setProductId(item.productId);
        }

        const auto deliveryIt = deliveries_.find(orderData.deliveryKey);

        if (deliveryIt == deliveries_.end()) {
            throw std::runtime_error(
                "Файл сохранения повреждён: неизвестная доставка '" +
                orderData.deliveryKey + "'"
            );
        }

        auto order = std::make_shared<Order>(
            orderData.id,
            orderData.clientId,
            orderData.region,
            snapshot,
            deliveryIt->second
        );

        order->restoreState(
            statusFromString(orderData.status),
            momentOf(orderData.createdAtEpoch),
            orderData.discountAmount,
            orderData.cashback,
            orderData.paidAmount,
            orderData.freeDelivery,
            orderData.appliedDiscounts
        );

        newManager->restoreOrder(order);
    }

    // Оборот (история Observer-событий оплаты/возврата).
    std::vector<OrderManager::TurnoverEntry> entries;
    entries.reserve(memento.turnoverData.size());

    for (const TurnoverData& entry : memento.turnoverData) {
        entries.push_back(OrderManager::TurnoverEntry{
            momentOf(entry.occurredAtEpoch),
            entry.amount
        });
    }

    newManager->restoreTurnover(entries);

    // Атомарная подмена рабочего состояния.
    mainWarehouse_ = std::move(newMain);
    branchWarehouse_ = std::move(newBranch);
    manager_ = newManager;
    service_ = std::make_shared<ServiceLoggingProxy>(manager_);

    // Реестр резервов: активные заказы заново занимают свои позиции.
    activeOrderIdsByProduct_.clear();

    for (const std::shared_ptr<Order>& order : manager_->getOrders()) {
        if (!order->isActive()) {
            continue;
        }

        for (const lab2::Product& item : order->getProducts()) {
            activeOrderIdsByProduct_[item.getProductId()].insert(order->getId());
        }
    }

    ServiceLoggingProxy::log(
        LogSource::Load,
        "Состояние восстановлено из снимка: каталог " +
            std::to_string(memento.productsData.size()) +
            ", заказы " + std::to_string(memento.ordersData.size())
    );
}
