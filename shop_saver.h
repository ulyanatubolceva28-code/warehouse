#pragma once

#include <string>

class ShopFacade;

// Сохранение состояния магазина в файл (работа №5).
// Создаёт снимок у Originator'а (ShopFacade) и записывает его в файл
// по зафиксированному формату: заголовок (сигнатура, версия, CRC32
// тела) + текстовое тело. Работа с файлом — по идиоме RAII.
class ShopSaver {
public:
    // save(const ShopSystem&, filename) из ТЗ; ShopFacade — ядро системы.
    void save(const ShopFacade& system, const std::string& filename) const;
};
