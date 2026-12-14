#pragma once

// Дополнительные автотесты индивидуального модуля земельного налога.
// Файл размещается рядом с variant_mine.hpp:
// src/modules/individual/land_tax_tests.hpp

#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "variant_mine.hpp"

namespace LandTaxTests {

    inline bool nearly_equal(long double a, long double b) {
        return std::fabs(a - b) < 1e-9L;
    }

    inline std::vector<std::pair<std::string, bool>> run() {
        using TaskVariant::Input;
        using TaskVariant::Output;

        std::vector<std::pair<std::string, bool>> tests;

        const auto add = [&tests](const std::string& group,
            const std::string& name,
            bool ok) {
                tests.emplace_back(group + ": " + name, ok);
            };

        // 1. Контрольный пример № 1 из индивидуального задания.
        {
            const Input in = TaskVariant::parse("[2500000, 0.3]");
            const std::string err = TaskVariant::validate(in);
            const Output out = TaskVariant::calculate(in);
            add("Расчёт", "Пример 1: 2 500 000 руб. и 0,3%",
                err.empty() && out.tax_amount == 7500);
        }

        // 2. Контрольный пример № 2 из индивидуального задания.
        {
            const Input in = TaskVariant::parse("[5000000, 0.1]");
            const std::string err = TaskVariant::validate(in);
            const Output out = TaskVariant::calculate(in);
            add("Расчёт", "Пример 2: 5 000 000 руб. и 0,1%",
                err.empty() && out.tax_amount == 5000);
        }

        // 3. Разбор JSON-объекта с английскими именами полей.
        {
            const Input in = TaskVariant::parse(
                R"({"cadastral_value":2500000,"tax_rate":0.3})");
            add("Разбор JSON", "Английские имена полей",
                TaskVariant::validate(in).empty());
        }

        // 4. Разбор JSON-объекта с русскими именами полей.
        {
            const Input in = TaskVariant::parse(
                R"({"кадастровая_стоимость":2500000,"налоговая_ставка":0.3})");
            add("Разбор JSON", "Русские имена полей",
                TaskVariant::validate(in).empty());
        }

        // 5. Разбор JSON-объекта с альтернативными camelCase-именами.
        {
            const Input in = TaskVariant::parse(
                R"({"кадастроваяСтоимость":2500000,"налоговаяСтавка":0.3})");
            add("Разбор JSON", "Альтернативные имена полей",
                TaskVariant::validate(in).empty());
        }

        // 6. Нулевая кадастровая стоимость допустима.
        {
            const Input in = TaskVariant::parse("[0, 0.01]");
            const Output out = TaskVariant::calculate(in);
            add("Границы", "Нулевая кадастровая стоимость",
                TaskVariant::validate(in).empty() && out.tax_amount == 0);
        }

        // 7. Минимальная допустимая ставка.
        {
            const Input in = TaskVariant::parse("[100000, 0.01]");
            const Output out = TaskVariant::calculate(in);
            add("Границы", "Минимальная ставка 0,01%",
                TaskVariant::validate(in).empty() && out.tax_amount == 10);
        }

        // 8. Максимальная допустимая ставка.
        {
            const Input in = TaskVariant::parse("[100000, 1.5]");
            const Output out = TaskVariant::calculate(in);
            add("Границы", "Максимальная ставка 1,5%",
                TaskVariant::validate(in).empty() && out.tax_amount == 1500);
        }

        // 9. Максимальная кадастровая стоимость и максимальная ставка.
        {
            const Input in = TaskVariant::parse("[1000000000000, 1.5]");
            const Output out = TaskVariant::calculate(in);
            add("Границы", "Максимальная стоимость 10^12 руб.",
                TaskVariant::validate(in).empty() &&
                out.tax_amount == 15000000000LL);
        }

        // 10. Проверка округления до целых рублей.
        {
            const Input in = TaskVariant::parse("[1000, 0.15]");
            const Output out = TaskVariant::calculate(in);
            add("Расчёт", "Округление результата до целых рублей",
                TaskVariant::validate(in).empty() && out.tax_amount == 2);
        }

        // 11. Отрицательная кадастровая стоимость недопустима.
        {
            const Input in = TaskVariant::parse("[-1000, 0.3]");
            add("Валидация", "Отрицательная кадастровая стоимость",
                !TaskVariant::validate(in).empty());
        }

        // 12. Стоимость выше установленного максимума недопустима.
        {
            const Input in = TaskVariant::parse("[1000000000001, 0.3]");
            add("Валидация", "Стоимость выше 10^12 руб.",
                !TaskVariant::validate(in).empty());
        }

        // 13. Ставка ниже минимального значения недопустима.
        {
            const Input in = TaskVariant::parse("[100000, 0.009]");
            add("Валидация", "Ставка ниже 0,01%",
                !TaskVariant::validate(in).empty());
        }

        // 14. Ставка выше максимального значения недопустима.
        {
            const Input in = TaskVariant::parse("[100000, 1.51]");
            add("Валидация", "Ставка выше 1,5%",
                !TaskVariant::validate(in).empty());
        }

        // 15. Отсутствие кадастровой стоимости.
        {
            const Input in = TaskVariant::parse(R"({"tax_rate":0.3})");
            add("Ошибочные данные", "Отсутствует кадастровая стоимость",
                !TaskVariant::validate(in).empty());
        }

        // 16. Отсутствие налоговой ставки.
        {
            const Input in = TaskVariant::parse(R"({"cadastral_value":2500000})");
            add("Ошибочные данные", "Отсутствует налоговая ставка",
                !TaskVariant::validate(in).empty());
        }

        // 17. Строковое значение вместо числа.
        {
            const Input in = TaskVariant::parse(
                R"({"cadastral_value":"2500000","tax_rate":0.3})");
            add("Ошибочные данные", "Строка вместо числового значения",
                !TaskVariant::validate(in).empty());
        }

        // 18. Неподдерживаемый тип корневого JSON-значения.
        {
            const Input in = TaskVariant::parse("2500000");
            add("Ошибочные данные", "Число вместо объекта или массива",
                !TaskVariant::validate(in).empty());
        }

        // 19. Массив содержит не два элемента.
        {
            const Input in = TaskVariant::parse("[2500000]");
            add("Ошибочные данные", "Массив с недостаточным количеством элементов",
                !TaskVariant::validate(in).empty());
        }

        // 20. Формирование итогового JSON с тремя обязательными полями.
        {
            const Input in = TaskVariant::parse("[2500000, 0.3]");
            const bool valid = TaskVariant::validate(in).empty();
            const std::string json =
                TaskVariant::to_json(TaskVariant::calculate(in));
            const bool fields_present =
                json.find("\"сумма_налога\"") != std::string::npos &&
                json.find("\"база_налогообложения\"") != std::string::npos &&
                json.find("\"примененная_ставка\"") != std::string::npos &&
                json.find("Налог к уплате: 7500 руб.") != std::string::npos;
            add("Формирование ответа", "JSON содержит три результата расчёта",
                valid && fields_present);
        }

        return tests;
    }

} // namespace LandTaxTests
