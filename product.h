#pragma once
#include <string>
#include <memory>
#include <iostream>
#include "attributes.h"

class Warehouse;

class Product {
protected:
    static int nextId_;
    int id_;
    std::string name_;
    Price price_;
    Quantity quantity_;
    Weight weight_;
    Warehouse* owner_;

public:
    Product(int id, std::string name, Price price, Quantity quantity, Weight weight);
    virtual ~Product() = default;

    virtual std::unique_ptr<Product> clone() const = 0;
    virtual void print() const = 0;

    // Категория товара (общий контракт для интеграции с заказами работы №2).
    virtual std::string getCategory() const;

    int getId() const;
    std::string getName() const;
    double getPrice() const;
    int getQuantity() const;
    double getWeight() const;

    void setOwner(Warehouse* owner);
    Warehouse* getOwner() const;

    // Изменение каталоговых атрибутов (валидация внутри обёрток-атрибутов).
    void setPrice(double newPrice);
    void setQuantity(int newQuantity);

    void transferTo(Warehouse& target);
};

// Единое строковое представление товара (работа №4): используется
// логированием и отчётами.
std::ostream& operator<<(std::ostream& stream, const Product& product);