#pragma once

#include "shop_memento.h"

#include <string>

// Загрузка состояния магазина из файла (работа №5).
// Перед разбором выполняет FileValidator::validate-цепочку: сигнатура,
// версия формата, контрольная сумма тела. При любой ошибке загрузка
// отменяется исключением — рабочее состояние не заменяется.
class ShopLoader {
public:
    // load(filename) из ТЗ: возвращает готовый снимок.
    ShopMemento load(const std::string& filename) const;
};
