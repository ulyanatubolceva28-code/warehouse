#include "shop_saver.h"

#include "file_validator.h"
#include "shop_facade.h"
#include "shop_memento.h"

#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

void ShopSaver::save(
    const ShopFacade& system,
    const std::string& filename
) const {
    // Снимок состояния собирается у Originator'а. Сохранение не меняет
    // рабочее состояние магазина и не прерывает его работу.
    ShopMemento memento = system.createMemento();

    const std::string body = memento.serializeBody();

    // Контрольная сумма тела фиксируется в снимке.
    memento.checksum = FileValidator::crc32(body);

    std::ostringstream header;
    header << FileValidator::SIGNATURE << '\n'
           << "FORMAT_VERSION " << FileValidator::CURRENT_VERSION << '\n'
           << "CHECKSUM crc32:" << std::hex << std::setw(8)
           << std::setfill('0') << FileValidator::crc32(body) << '\n';

    // RAII: ofstream закрыт деструктором при любом выходе (успех или
    // исключение). Каждая запись проверяется.
    std::ofstream out(filename);

    if (!out.is_open()) {
        throw std::runtime_error(
            "Не удалось открыть файл сохранения '" + filename + "' для записи"
        );
    }

    out << header.str() << body;

    out.flush();

    if (!out.good()) {
        throw std::runtime_error(
            "Ошибка записи файла сохранения '" + filename + "'"
        );
    }
}
