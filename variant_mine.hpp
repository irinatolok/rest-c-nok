#pragma once

#include <string>
#include <algorithm>
#include <cctype>
#include <stdexcept>
#include "../../json.hpp"

namespace TaskVariant {

    struct Input {
        long long chislo_a = 0;
        long long chislo_b = 0;
        std::string metod_rascheta = "через_НОД";
        bool parse_error = false;
    };

    struct Output {
        std::string naimenshee_obshee_kratnoe;
        std::string kolichestvo_operaciy;
        std::string ispolzovannyy_metod;
    };

    // Поиск значения поля в JSON
    inline bool find_value(
        const std::string& json,
        const std::string& key,
        size_t& pos
    ) {
        std::string search = "\"" + key + "\"";
        size_t p = json.find(search);

        if (p == std::string::npos)
            return false;

        p = json.find(':', p + search.size());

        if (p == std::string::npos)
            return false;

        pos = p + 1;

        while (pos < json.size() &&
            std::isspace(static_cast<unsigned char>(json[pos]))) {
            ++pos;
        }

        return true;
    }

    // Чтение целого числа
    inline bool read_integer(
        const std::string& json,
        const std::string& key,
        long long& value
    ) {
        size_t pos;

        if (!find_value(json, key, pos))
            return false;

        try {
            size_t used = 0;
            value = std::stoll(json.substr(pos), &used);

            if (used == 0)
                return false;

            size_t end = pos + used;

            while (end < json.size() &&
                std::isspace(static_cast<unsigned char>(json[end]))) {
                ++end;
            }

            if (end >= json.size() ||
                (json[end] != ',' && json[end] != '}')) {
                return false;
            }

            return true;
        }
        catch (...) {
            return false;
        }
    }

    // Чтение строкового значения
    inline bool read_string(
        const std::string& json,
        const std::string& key,
        std::string& value
    ) {
        size_t pos;

        if (!find_value(json, key, pos))
            return false;

        if (pos >= json.size() || json[pos] != '"')
            return false;

        ++pos;
        value.clear();

        while (pos < json.size()) {
            char c = json[pos++];

            if (c == '"')
                return true;

            if (c == '\\') {
                if (pos >= json.size())
                    return false;

                char escaped = json[pos++];

                switch (escaped) {
                case '"': value += '"'; break;
                case '\\': value += '\\'; break;
                case '/': value += '/'; break;
                case 'n': value += '\n'; break;
                case 'r': value += '\r'; break;
                case 't': value += '\t'; break;
                default: return false;
                }
            }
            else {
                value += c;
            }
        }

        return false;
    }

    // Разбор входных данных
    inline Input parse(const std::string& json) {
        Input in;

        size_t first = json.find_first_not_of(" \t\n\r");
        size_t last = json.find_last_not_of(" \t\n\r");

        if (first == std::string::npos ||
            json[first] != '{' ||
            json[last] != '}') {
            in.parse_error = true;
            return in;
        }

        if (!read_integer(json, "число_a", in.chislo_a) ||
            !read_integer(json, "число_b", in.chislo_b)) {
            in.parse_error = true;
            return in;
        }

        size_t pos;

        if (find_value(json, "метод_расчета", pos)) {
            if (!read_string(json, "метод_расчета",
                in.metod_rascheta)) {
                in.parse_error = true;
            }
        }

        return in;
    }
    // Проверка входных данных
    inline std::string validate(const Input& in) {
        if (in.parse_error)
            return "Ошибка: неверный формат входных данных.";

        if (in.chislo_a < 1 || in.chislo_a > 1000000)
            return "Ошибка: число_a должно быть от 1 до 1000000.";

        if (in.chislo_b < 1 || in.chislo_b > 1000000)
            return "Ошибка: число_b должно быть от 1 до 1000000.";

        if (in.metod_rascheta != "через_НОД" &&
            in.metod_rascheta != "перебор") {
            return "Ошибка: неизвестный метод расчета.";
        }

        return "";
    }

    // Вычисление НОК
    inline Output calculate(const Input& in) {
        Output out;

        long long a = in.chislo_a;
        long long b = in.chislo_b;
        long long operacii = 0;
        long long nok = 0;

        if (in.metod_rascheta == "через_НОД") {

            long long x = a;
            long long y = b;

            // Алгоритм Евклида
            while (y != 0) {
                long long temp = y;
                y = x % y;
                x = temp;
                operacii++;
            }

            long long nod = x;
            nok = (a / nod) * b;
        }
        else {

            long long max_val = std::max(a, b);
            long long min_val = std::min(a, b);

            // Перебор возможных значений НОК
            long long candidate = max_val;

            while (true) {
                operacii++;

                if (candidate % min_val == 0) {
                    nok = candidate;
                    break;
                }

                candidate += max_val;
            }
        }

        out.naimenshee_obshee_kratnoe = std::to_string(nok);
        out.kolichestvo_operaciy = std::to_string(operacii);
        out.ispolzovannyy_metod = in.metod_rascheta;

        return out;
    }

    // Формирование JSON-ответа
    inline std::string to_json(const Output& out) {
        JObj o;

        o.str("наименьшее_общее_кратное",
            out.naimenshee_obshee_kratnoe);

        o.str("количество_операций",
            out.kolichestvo_operaciy);

        o.str("использованный_метод",
            out.ispolzovannyy_metod);

        return o.str();
    }

}
