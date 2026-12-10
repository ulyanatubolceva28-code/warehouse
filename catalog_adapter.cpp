#include "catalog_adapter.h"

#include "factory.h"
#include "products.h"

#include <algorithm>
#include <cctype>

namespace {

std::string toLower(std::string value) {
    std::transform(
        value.begin(),
        value.end(),
        value.begin(),
        [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); }
    );

    return value;
}

}

std::unique_ptr<Product> createCatalogProduct(
    const std::string& typeName,
    const std::string& name,
    double price,
    int quantity,
    std::string& categoryOut,
    double& unitWeightOut
) {
    return createCatalogProductWithId(
        typeName, name, price, quantity, 0, categoryOut, unitWeightOut
    );
}

std::unique_ptr<Product> createCatalogProductWithId(
    const std::string& typeName,
    const std::string& name,
    double price,
    int quantity,
    int productId,
    std::string& categoryOut,
    double& unitWeightOut
) {
    const std::string normalizedType = toLower(typeName);

    // Типы и массы по умолчанию согласованы со сценариями работы №2
    // (смартфон 0.25 кг, ноутбук 3.0 кг, молоко 1.0 кг и т.д.).
    // Гарантия/ОС/материал/размер/срок годности берутся из универсального
    // метода фабрики №1 ProductFactory::createProduct.
    ProductType type;
    double defaultWeight = 0.0;

    if (normalizedType == "smartphone") {
        type = ProductType::Smartphone;
        defaultWeight = 0.25;
    } else if (normalizedType == "laptop") {
        type = ProductType::Laptop;
        defaultWeight = 3.0;
    } else if (normalizedType == "tshirt") {
        type = ProductType::TShirt;
        defaultWeight = 0.25;
    } else if (normalizedType == "jacket") {
        type = ProductType::Jacket;
        defaultWeight = 1.0;
    } else if (normalizedType == "milk") {
        type = ProductType::Milk;
        defaultWeight = 1.0;
    } else if (normalizedType == "bread") {
        type = ProductType::Bread;
        defaultWeight = 0.5;
    } else {
        return nullptr;
    }

    // ID 0 → фабрика №1 выдаёт следующий автоматически; при восстановлении
    // из снимка передаётся сохранённый ID (счётчик поднимается фабрикой).
    std::unique_ptr<Product> product = ProductFactory::createProduct(
        type,
        productId,
        name,
        price,
        quantity,
        defaultWeight
    );

    categoryOut = product->getCategory();
    unitWeightOut = product->getWeight();

    return product;
}

std::vector<std::string> catalogTypeNames() {
    return {
        "Smartphone",
        "Laptop",
        "TShirt",
        "Jacket",
        "Milk",
        "Bread"
    };
}
