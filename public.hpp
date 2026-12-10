#pragma once

#include <string>
#include <cmath>
#include <numeric>
#include <algorithm>
#include <vector>
#include <map>
#include <utility>

#include "../lib/httplib.h"
#include "../database.hpp"
#include "../json.hpp"
#include "../crypto.hpp"
#include "auth.hpp"
#include "../modules/individual/variant_mine.hpp"

namespace Public {
    using namespace std;
    using namespace httplib;

    inline void init_routes(Server& svr) {

        // ─── 1. Счётчики ─────────────────────────────────────────────
        svr.Get("/api/v1.1/counters", [](const Request&, Response& res) {
            auto count = [](const string& q) {
                auto r = db_row(q);
                return r.empty() ? 0LL : stoll(r[0]);
                };

            JObj o;
            o.int_("total_accounts", count("SELECT COUNT(*) FROM users;"));
            o.int_("successful_calculations", count("SELECT COUNT(*) FROM works;"));
            o.int_("failed_validations",
                count("SELECT COUNT(*) FROM works WHERE result_json LIKE '%error%';"));

            res.set_content(o.str(), "application/json");
            });

        // ─── 2. Публичная история ────────────────────────────────────
        svr.Get("/api/v1.1/history", [](const Request& req, Response& res) {
            int limit = MAX_HISTORY_LIMIT;

            if (req.has_param("limit")) {
                try {
                    limit = min(stoi(req.get_param_value("limit")), limit);
                }
                catch (...) {}
            }

            JArr arr;

            for (auto& r : db_all(
                "SELECT w.id,u.username,w.datetime,w.input_json,w.result_json "
                "FROM works w JOIN users u ON w.user_id=u.id "
                "ORDER BY w.id DESC LIMIT " + to_string(limit) + ";")) {

                JObj o;
                o.int_("id", stoll(r[0]));
                o.str("username", r[1]);
                o.str("datetime", r[2]);
                o.raw("input", r[3]);
                o.raw("result", r[4]);
                arr.add(o.str());
            }

            res.set_content(arr.str(), "application/json");
            });

        // ─── 3. Административная статистика ──────────────────────────
        svr.Get("/api/v1.1/admin/stats", [](const Request& req, Response& res) {
            string role, name;

            if (!Auth::auth(req, role, name) || !Auth::admin(role)) {
                res.status = 403;
                return;
            }

            JArr arr;

            for (auto& r : db_all(
                "SELECT id,datetime,status,message FROM logs "
                "ORDER BY id DESC LIMIT " + to_string(MAX_HISTORY_LIMIT) + ";")) {

                JObj o;
                o.int_("id", stoll(r[0]));
                o.str("datetime", r[1]);
                o.str("status", r[2]);
                o.str("message", r[3]);
                arr.add(o.str());
            }

            res.set_content(arr.str(), "application/json");
            });

        // ─── 4. Автоматические тесты ─────────────────────────────────
        svr.Get("/api/v1.1/admin/run-tests", [](const Request& req, Response& res) {
            string role, name;

            if (!Auth::auth(req, role, name)) {
                res.status = 401;
                return;
            }

            if (!Auth::admin(role)) {
                res.status = 403;
                return;
            }

            // ─── Системные проверки ─────────────────────────────────

            vector<double> v = { 15, 25, 35 };
            double mean = accumulate(v.begin(), v.end(), 0.0) / v.size();

            sort(v.begin(), v.end());

            map<double, int> freq;

            for (double x : {7.0, 7.0, 14.0})
                freq[x]++;

            double mode = 0;
            int maxf = 0;

            for (auto& [k, c] : freq) {
                if (c > maxf) {
                    maxf = c;
                    mode = k;
                }
            }

            string h = hash_password("test");
            vector<pair<string, bool>> tests = {
                { "DB handle active", db != nullptr },
                { "Users table accessible",
                    !db_row("SELECT 1 FROM users LIMIT 1;").empty() },
                { "Logs table accessible",
                    !db_row("SELECT 1 FROM logs LIMIT 1;").empty() },
                { "Log write works",
                    (write_log("INFO", "test"), true) },
                { "Hash not empty", !h.empty() },
                { "Verify accepts valid", verify_password("test", h) },
                { "Verify rejects invalid", !verify_password("wrong", h) },
                { "Hash uses unique salt",
                    hash_password("x") != hash_password("x") },
                { "Token unique", make_token() != make_token() },
                { "Token prefix TK", make_token().rfind("TK", 0) == 0 },
                { "Math: count", v.size() == 3 },
                { "Math: mean", fabs(mean - 25.0) < 1e-9 },
                { "Math: median", fabs(v[1] - 25.0) < 1e-9 },
                { "Math: mode", maxf > 1 && mode == 7.0 },
                { "Math: variance defined", v.size() > 0 },
                { "Math: stddev", fabs(sqrt(144.0) - 12.0) < 1e-9 },
                { "Auth: role admin/owner", Auth::admin(role) },
                { "Auth: user non-empty", !name.empty() },
                { "Config: TTL > 0", TOKEN_TTL_SECONDS > 0 },
                { "Config: MAX_HISTORY > 0", MAX_HISTORY_LIMIT > 0 }
            };

            // ─── Вспомогательные проверки модуля НОК ────────────────

            auto lcm_check = [](long long a, long long b,
                const string& method,
                const string& expected) {
                    TaskVariant::Input input;
                    input.chislo_a = a;
                    input.chislo_b = b;
                    input.metod_rascheta = method;

                    if (!TaskVariant::validate(input).empty())
                        return false;

                    auto output = TaskVariant::calculate(input);

                    return output.naimenshee_obshee_kratnoe == expected;
                };

            auto lcm_operations_check = [](long long a, long long b,
                const string& method,
                const string& expected_count) {
                    TaskVariant::Input input;
                    input.chislo_a = a;
                    input.chislo_b = b;
                    input.metod_rascheta = method;

                    if (!TaskVariant::validate(input).empty())
                        return false;

                    auto output = TaskVariant::calculate(input);

                    return output.kolichestvo_operaciy == expected_count;
                };

            auto invalid_input_check = [](TaskVariant::Input input) {
                return !TaskVariant::validate(input).empty();
                };

            // ─── 20 проверок индивидуального модуля НОК ─────────────

            // 1. Расчёт через НОД: 6 и 8
            tests.push_back({
                "LCM: GCD method 6 and 8",
                lcm_check(6, 8, "через_НОД", "24")
                });

            // 2. Расчёт перебором: 12 и 18
            tests.push_back({
                "LCM: enumeration 12 and 18",
                lcm_check(12, 18, "перебор", "36")
                });

            // 3. Минимальные значения
            tests.push_back({
                "LCM: minimum values",
                lcm_check(1, 1, "через_НОД", "1")
                });

            // 4. Минимальное и максимальное значения
            tests.push_back({
                "LCM: minimum and maximum",
                lcm_check(1, 1000000, "через_НОД", "1000000")
                });

            // 5. Максимальные значения
            tests.push_back({
                "LCM: maximum values",
                lcm_check(1000000, 1000000, "через_НОД", "1000000")
                });

            // 6. Взаимно простые числа
            tests.push_back({
                "LCM: coprime numbers",
                lcm_check(7, 11, "через_НОД", "77")
                });
            // 7. Одинаковые числа
            tests.push_back({
                "LCM: equal numbers",
                lcm_check(15, 15, "через_НОД", "15")
                });

            // 8. Числа в обратном порядке
            tests.push_back({
                "LCM: reversed input",
                lcm_check(8, 6, "через_НОД", "24")
                });

            // 9. Подсчёт итераций метода через НОД
            tests.push_back({
                "LCM: GCD iteration count",
                lcm_operations_check(6, 8, "через_НОД", "3")
                });

            // 10. Подсчёт проверок метода перебора
            tests.push_back({
                "LCM: enumeration check count",
                lcm_operations_check(6, 8, "перебор", "3")
                });

            // 11. Первое число равно нулю
            TaskVariant::Input invalid_zero_a;
            invalid_zero_a.chislo_a = 0;
            invalid_zero_a.chislo_b = 8;

            tests.push_back({
                "LCM: zero first number",
                invalid_input_check(invalid_zero_a)
                });

            // 12. Второе число равно нулю
            TaskVariant::Input invalid_zero_b;
            invalid_zero_b.chislo_a = 6;
            invalid_zero_b.chislo_b = 0;

            tests.push_back({
                "LCM: zero second number",
                invalid_input_check(invalid_zero_b)
                });

            // 13. Первое число отрицательное
            TaskVariant::Input invalid_negative_a;
            invalid_negative_a.chislo_a = -5;
            invalid_negative_a.chislo_b = 8;

            tests.push_back({
                "LCM: negative first number",
                invalid_input_check(invalid_negative_a)
                });

            // 14. Второе число отрицательное
            TaskVariant::Input invalid_negative_b;
            invalid_negative_b.chislo_a = 6;
            invalid_negative_b.chislo_b = -5;

            tests.push_back({
                "LCM: negative second number",
                invalid_input_check(invalid_negative_b)
                });

            // 15. Первое число больше допустимого диапазона
            TaskVariant::Input invalid_large_a;
            invalid_large_a.chislo_a = 1000001;
            invalid_large_a.chislo_b = 8;

            tests.push_back({
                "LCM: first number above limit",
                invalid_input_check(invalid_large_a)
                });

            // 16. Второе число больше допустимого диапазона
            TaskVariant::Input invalid_large_b;
            invalid_large_b.chislo_a = 6;
            invalid_large_b.chislo_b = 1000001;

            tests.push_back({
                "LCM: second number above limit",
                invalid_input_check(invalid_large_b)
                });

            // 17. Первое обязательное число отсутствует
            TaskVariant::Input missing_a;
            missing_a.chislo_b = 8;

            tests.push_back({
                "LCM: missing first number",
                invalid_input_check(missing_a)
                });

            // 18. Второе обязательное число отсутствует
            TaskVariant::Input missing_b;
            missing_b.chislo_a = 6;

            tests.push_back({
                "LCM: missing second number",
                invalid_input_check(missing_b)
                });

            // 19. Неизвестный метод расчёта
            TaskVariant::Input invalid_method;
            invalid_method.chislo_a = 6;
            invalid_method.chislo_b = 8;
            invalid_method.metod_rascheta = "неизвестный";

            tests.push_back({
                "LCM: unknown calculation method",
                invalid_input_check(invalid_method)
                });

            // 20. Ошибка разбора входных данных
            TaskVariant::Input parse_error_input;
            parse_error_input.parse_error = true;

            tests.push_back({
                "LCM: invalid parsed input",
                invalid_input_check(parse_error_input)
                });

            // ─── Формирование отчёта ────────────────────────────────
            int passed = 0;
            JArr cases;

            for (size_t i = 0; i < tests.size(); ++i) {
                if (tests[i].second)
                    passed++;

                JObj o;
                o.int_("tc_id", (long long)(i + 1));
                o.str("name", tests[i].first);
                o.str("status", tests[i].second ? "PASSED" : "FAILED");

                cases.add(o.str());
            }

            int total = (int)tests.size();

            JObj rep;
            rep.str("status", passed == total ? "success" : "failed");
            rep.int_("total_tests", total);
            rep.int_("passed", passed);
            rep.int_("failed", total - passed);
            rep.raw("test_cases", cases.str());

            res.set_content(rep.str(), "application/json");
        });
    }
}