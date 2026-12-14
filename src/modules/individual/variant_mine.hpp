#pragma once
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <limits>
#include <sstream>
#include <string>

namespace TaskVariant {

    struct Input {
        long double cadastral_value = 0.0L;
        long double tax_rate = 0.0L;
        bool has_cadastral_value = false;
        bool has_tax_rate = false;
        std::string parse_error;
    };

    struct Output {
        long long tax_amount = 0;
        long double tax_base = 0.0L;
        long double applied_rate = 0.0L;
    };

    namespace detail {

        class JsonNumberReader {
        public:
            explicit JsonNumberReader(const std::string& source) : source_(source) {}

            const std::string& error() const { return error_; }

            bool parse(Input& input) {
                skip_ws();
                if (pos_ >= source_.size()) return fail("Пустое тело запроса");

                if (source_[pos_] == '[') {
                    return parse_array(input);
                }
                if (source_[pos_] == '{') {
                    return parse_object(input);
                }
                return fail("Ожидается JSON-объект или массив из двух чисел");
            }

        private:
            const std::string& source_;
            std::size_t pos_ = 0;

            bool fail(const std::string& message) {
                error_ = message;
                return false;
            }

            std::string error_;

            void skip_ws() {
                while (pos_ < source_.size() &&
                    (source_[pos_] == ' ' || source_[pos_] == '\n' ||
                        source_[pos_] == '\r' || source_[pos_] == '\t')) {
                    ++pos_;
                }
            }

            bool consume(char expected) {
                skip_ws();
                if (pos_ >= source_.size() || source_[pos_] != expected) return false;
                ++pos_;
                return true;
            }

            bool parse_string(std::string& result) {
                skip_ws();
                if (!consume('"')) return false;
                result.clear();
                while (pos_ < source_.size()) {
                    char c = source_[pos_++];
                    if (c == '"') return true;
                    if (c == '\\') {
                        if (pos_ >= source_.size()) return false;
                        char escaped = source_[pos_++];
                        switch (escaped) {
                        case '"': result += '"'; break;
                        case '\\': result += '\\'; break;
                        case '/': result += '/'; break;
                        case 'b': result += '\b'; break;
                        case 'f': result += '\f'; break;
                        case 'n': result += '\n'; break;
                        case 'r': result += '\r'; break;
                        case 't': result += '\t'; break;
                        default: return false;
                        }
                    }
                    else {
                        if (static_cast<unsigned char>(c) < 0x20) return false;
                        result += c;
                    }
                }
                return false;
            }

            bool parse_number(long double& value) {
                skip_ws();
                if (pos_ >= source_.size()) return false;
                const std::size_t start = pos_;
                if (source_[pos_] == '-') ++pos_;
                if (pos_ >= source_.size()) return false;

                if (source_[pos_] == '0') {
                    ++pos_;
                }
                else {
                    if (source_[pos_] < '1' || source_[pos_] > '9') return false;
                    while (pos_ < source_.size() && source_[pos_] >= '0' && source_[pos_] <= '9') ++pos_;
                }
                if (pos_ < source_.size() && source_[pos_] == '.') {
                    ++pos_;
                    const std::size_t fraction_start = pos_;
                    while (pos_ < source_.size() && source_[pos_] >= '0' && source_[pos_] <= '9') ++pos_;
                    if (fraction_start == pos_) return false;
                }
                if (pos_ < source_.size() && (source_[pos_] == 'e' || source_[pos_] == 'E')) {
                    ++pos_;
                    if (pos_ < source_.size() && (source_[pos_] == '+' || source_[pos_] == '-')) ++pos_;
                    const std::size_t exponent_start = pos_;
                    while (pos_ < source_.size() && source_[pos_] >= '0' && source_[pos_] <= '9') ++pos_;
                    if (exponent_start == pos_) return false;
                }

                const std::string token = source_.substr(start, pos_ - start);
                char* end = nullptr;
                value = std::strtold(token.c_str(), &end);
                return end == token.c_str() + token.size() && std::isfinite(value);
            }

            bool parse_array(Input& input) {
                consume('[');
                if (!parse_number(input.cadastral_value)) return fail("Первый элемент массива должен быть числом");
                input.has_cadastral_value = true;
                if (!consume(',')) return fail("Ожидается второе число после запятой");
                if (!parse_number(input.tax_rate)) return fail("Второй элемент массива должен быть числом");
                input.has_tax_rate = true;
                if (!consume(']')) return fail("Массив должен содержать ровно два числа");
                skip_ws();
                if (pos_ != source_.size()) return fail("Лишние данные после JSON-массива");
                return true;
            }

            bool parse_object(Input& input) {
                consume('{');
                skip_ws();
                if (consume('}')) return fail("JSON-объект не должен быть пустым");

                while (pos_ < source_.size()) {
                    std::string key;
                    if (!parse_string(key)) return fail("Некорректное имя поля JSON-объекта");
                    if (!consume(':')) return fail("После имени поля ожидается двоеточие");

                    long double number = 0.0L;
                    if (!parse_number(number)) return fail("Поля кадастровой стоимости и ставки должны быть числами");

                    if (key == "cadastral_value" || key == "кадастровая_стоимость" || key == "кадастроваяСтоимость") {
                        if (input.has_cadastral_value) return fail("Поле кадастровой стоимости указано повторно");
                        input.cadastral_value = number;
                        input.has_cadastral_value = true;
                    }
                    else if (key == "tax_rate" || key == "налоговая_ставка" || key == "налоговаяСтавка") {
                        if (input.has_tax_rate) return fail("Поле налоговой ставки указано повторно");
                        input.tax_rate = number;
                        input.has_tax_rate = true;
                    }
                    else {
                        return fail("Неизвестное поле JSON: " + key);
                    }

                    skip_ws();
                    if (consume('}')) break;
                    if (!consume(',')) return fail("Ожидается запятая или закрывающая фигурная скобка");
                }

                skip_ws();
                if (pos_ != source_.size()) return fail("Лишние данные после JSON-объекта");
                if (!input.has_cadastral_value || !input.has_tax_rate)
                    return fail("Необходимо указать кадастровую стоимость и налоговую ставку");
                return true;
            }
        };

        inline std::string format_number(long double value) {
            std::ostringstream stream;
            stream << std::fixed << std::setprecision(10) << value;
            std::string result = stream.str();
            while (!result.empty() && result.back() == '0') result.pop_back();
            if (!result.empty() && result.back() == '.') result.pop_back();
            if (result.empty()) result = "0";
            return result;
        }

        inline std::string json_escape(const std::string& value) {
            std::string result;
            for (unsigned char c : value) {
                switch (c) {
                case '"': result += "\\\""; break;
                case '\\': result += "\\\\"; break;
                case '\b': result += "\\b"; break;
                case '\f': result += "\\f"; break;
                case '\n': result += "\\n"; break;
                case '\r': result += "\\r"; break;
                case '\t': result += "\\t"; break;
                default:
                    if (c < 0x20) {
                        const char hex[] = "0123456789abcdef";
                        result += "\\u00";
                        result += hex[(c >> 4) & 0x0f];
                        result += hex[c & 0x0f];
                    }
                    else {
                        result += static_cast<char>(c);
                    }
                }
            }
            return result;
        }

    } // namespace detail

    // Разбор JSON-тела запроса. Поддерживаются объект с именованными полями
    // и массив [кадастровая_стоимость, налоговая_ставка].
    inline Input parse(const std::string& body) {
        Input input{};
        detail::JsonNumberReader reader(body);
        if (!reader.parse(input)) {
            input.parse_error = reader.error();
        }
        return input;
    }

    inline std::string validate(const Input& input) {
        if (!input.parse_error.empty()) return input.parse_error;
        if (!input.has_cadastral_value || !input.has_tax_rate)
            return "Необходимо указать кадастровую стоимость и налоговую ставку";
        if (!std::isfinite(input.cadastral_value) || !std::isfinite(input.tax_rate))
            return "Значения должны быть конечными числами";
        if (input.cadastral_value < 0.0L || input.cadastral_value > 1'000'000'000'000.0L)
            return "Кадастровая стоимость должна быть от 0 до 10^12 рублей";
        if (input.tax_rate < 0.01L || input.tax_rate > 1.5L)
            return "Налоговая ставка должна быть от 0.01 до 1.5 процента";
        return {};
    }

    inline Output calculate(const Input& input) {
        Output output{};
        output.tax_base = input.cadastral_value;
        output.applied_rate = input.tax_rate;
        output.tax_amount = std::llround(input.cadastral_value * input.tax_rate / 100.0L);
        return output;
    }

    inline std::string to_json(const Output& output) {
        const std::string tax = "Налог к уплате: " + std::to_string(output.tax_amount) + " руб.";
        const std::string base = "Кадастровая стоимость: " + detail::format_number(output.tax_base) + " руб.";
        const std::string rate = "Ставка: " + detail::format_number(output.applied_rate) + "%";

        return std::string("{\"сумма_налога\":\"") + detail::json_escape(tax) +
            "\",\"база_налогообложения\":\"" + detail::json_escape(base) +
            "\",\"примененная_ставка\":\"" + detail::json_escape(rate) + "\"}";
    }

} // namespace TaskVariant
