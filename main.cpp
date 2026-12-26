#include <iostream>                  // Ввод-вывод C++.
#include <vector>                    // Динамические массивы.
#include <string>                    // Строки.
#include <sstream>                   // Строковые потоки.
#include <numeric>                   // std::gcd.
#include <algorithm>                 // std::swap, std::transform.
#include <cctype>                    // tolower.
#include <cstdlib>                   // std::llabs, stoll, stoull.

#ifdef _WIN32                        // Если Windows:
#include <winsock2.h>                // Сокеты Winsock2.
#include <ws2tcpip.h>                // Доп. функции TCP/IP.
#pragma comment(lib, "ws2_32.lib")   // Линкуем ws2_32.lib.
#define CLOSE_SOCKET closesocket     // Закрытие сокета Windows.
#else                                // Linux / macOS:
#include <sys/socket.h>              // POSIX-сокеты.
#include <netinet/in.h>              // Адреса IPv4.
#include <unistd.h>                  // close().
#define CLOSE_SOCKET close           // Закрытие сокета POSIX.
#endif

using namespace std;                 // Пространство имён std.

// ===== ТОЧНАЯ ДРОБЬ =====
struct Frac {                        // Рациональное число num/den.
    long long num;                   // Числитель.
    long long den;                   // Знаменатель (>0).

    Frac(long long n = 0, long long d = 1) { // Конструктор 0/1 по умолчанию.
        if (d < 0) { n = -n; d = -d; } // Переносим минус в числитель.
        if (n == 0) { num = 0; den = 1; } // Ноль всегда 0/1.
        else {                       // Иначе сокращаем дробь.
            long long g = std::gcd(std::llabs(n), d); // НОД.
            num = n / g; den = d / g; // Делим на НОД.
        }
    }

    bool isZero() const { return num == 0; } // Проверка на ноль.
    bool isNeg()  const { return num < 0;  } // Проверка отрицательности.

    Frac operator+(const Frac& o) const { return Frac(num * o.den + o.num * den, den * o.den); } // Сложение.
    Frac operator-(const Frac& o) const { return Frac(num * o.den - o.num * den, den * o.den); } // Вычитание.
    Frac operator*(const Frac& o) const { return Frac(num * o.num, den * o.den); }               // Умножение.
    Frac operator/(const Frac& o) const { return Frac(num * o.den, den * o.num); }               // Деление.
    Frac operator-() const { return Frac(-num, den); }                                           // Унарный минус.

    bool operator==(const Frac& o) const { return num == o.num && den == o.den; } // Равенство.
    bool operator<(const Frac& o)  const { return num * o.den < o.num * den; }    // Меньше.
    bool operator>(const Frac& o)  const { return o < *this; }                    // Больше.

    string str() const {             // Строковое представление.
        if (den == 1) return to_string(num); // Целое.
        return to_string(num) + "/" + to_string(den); // Дробь.
    }
};

// ===== РАЗБОР ЧИСЛА =====
static Frac parseFrac(const string& s) { // Принимает "1/2", "-3", "0.5".
    size_t slash = s.find('/');      // Поиск косой черты.
    if (slash != string::npos)       // Если это дробь a/b:
        return Frac(stoll(s.substr(0, slash)), stoll(s.substr(slash + 1))); // Возвращаем a/b.
    size_t dot = s.find('.');        // Поиск десятичной точки.
    if (dot != string::npos) {       // Если десятичное:
        long long den = 1;           // Начальный знаменатель.
        for (size_t i = dot + 1; i < s.size(); ++i) den *= 10; // 10^k.
        string cleaned = s.substr(0, dot) + s.substr(dot + 1); // Убираем точку.
        return Frac(stoll(cleaned), den); // Точная дробь.
    }
    return Frac(stoll(s), 1);        // Целое число.
}

// ===== РЕЗУЛЬТАТ И ШАГИ =====
struct StepLog {                     // Одна симплекс-таблица.
    vector<vector<string>> table;    // (m+1) x (n+1): строки псевдоплана + строка Δ.
    vector<int> basis;               // Базисные столбцы (0-based).
    vector<string> cBasis;           // Значения C_баз.
    int leadRow = -1;                // Ведущая строка.
    int leadCol = -1;                // Ведущий столбец.
    string explanation;              // Пояснение шага.
};

struct SolveResult {                 // Результат решения.
    bool ok = false;                 // Корректно ли завершилось.
    string status;                   // "optimal" / "infeasible" / "error".
    string message;                  // Сообщение.
    vector<StepLog> steps;           // Таблицы по шагам.
    vector<Frac> solution;           // Вектор x*.
    Frac objective = Frac(0, 1);     // Значение Z_max.
};

// ===== СОХРАНЕНИЕ ШАГА =====
static void saveStep(SolveResult& res, const vector<vector<Frac>>& tab,
                     const vector<int>& basis, const vector<Frac>& c,
                     int leadRow, int leadCol, const string& expl) {
    StepLog log;                     // Создаём шаг.
    log.basis = basis;               // Копируем базис.
    log.leadRow = leadRow;           // Ведущая строка.
    log.leadCol = leadCol;           // Ведущий столбец.
    log.explanation = expl;          // Пояснение.
    int m = (int)basis.size();       // Число ограничений.
    int n = (int)c.size();           // Число переменных.
    log.table.assign(m + 1, vector<string>(n + 1)); // Выделяем строки.
    for (int i = 0; i <= m; ++i)     // По строкам.
        for (int j = 0; j <= n; ++j) // По столбцам.
            log.table[i][j] = tab[i][j].str(); // Дроби в строки.
    for (int k = 0; k < m; ++k)      // Заполняем C_баз.
        log.cBasis.push_back(c[basis[k]].str());
    res.steps.push_back(log);        // Добавляем шаг.
}

// ===== ДВОЙСТВЕННЫЙ СИМПЛЕКС-МЕТОД =====
static SolveResult solveDualSimplex(int m, int n, vector<vector<Frac>> A,
                                    vector<Frac> b, vector<Frac> c,
                                    vector<int> initBasis1Based) {
    SolveResult res;                 // Результат.
    if (m <= 0 || n <= 0) { res.status = "error"; res.message = "m и n должны быть > 0."; return res; } // Проверка.
    if ((int)initBasis1Based.size() != m) { res.status = "error"; res.message = "Базис должен содержать m столбцов."; return res; } // Проверка.

    vector<int> basis(m);            // Базис 0-based.
    for (int i = 0; i < m; ++i) {    // Проверяем и переводим номера.
        int col = initBasis1Based[i] - 1; // 1-based -> 0-based.
        if (col < 0 || col >= n) { res.status = "error"; res.message = "Неверный номер базисного столбца."; return res; } // Диапазон.
        basis[i] = col;              // Запоминаем.
        for (int j = 0; j < i; ++j)  // Проверка уникальности.
            if (basis[j] == basis[i]) { res.status = "error"; res.message = "Базисные столбцы повторяются."; return res; }
    }

    // Обращение B методом Гаусса-Жордана.
    vector<vector<Frac>> aug(m, vector<Frac>(2 * m, Frac(0, 1))); // [B | I].
    for (int i = 0; i < m; ++i) {    // Заполняем B.
        for (int k = 0; k < m; ++k) aug[i][k] = A[i][basis[k]]; // Столбцы базиса.
        aug[i][m + i] = Frac(1, 1);  // Единичная матрица.
    }
    for (int col = 0; col < m; ++col) { // Прямой ход.
        int pivotRow = -1;           // Ищем ненулевой элемент.
        for (int r = col; r < m; ++r) if (!aug[r][col].isZero()) { pivotRow = r; break; } // Нашли.
        if (pivotRow == -1) { res.status = "error"; res.message = "Базис вырожден (столбцы зависимы)."; return res; } // Вырожденность.
        if (pivotRow != col) swap(aug[pivotRow], aug[col]); // Перестановка строк.
        Frac div = aug[col][col];    // Ведущий элемент.
        for (int j = 0; j < 2 * m; ++j) aug[col][j] = aug[col][j] / div; // Нормировка строки.
        for (int r = 0; r < m; ++r) { // Исключение столбца.
            if (r == col) continue;  // Пропускаем ведущую строку.
            Frac factor = aug[r][col]; // Коэффициент.
            if (factor.isZero()) continue; // Уже ноль.
            for (int j = 0; j < 2 * m; ++j)
                aug[r][j] = aug[r][j] - factor * aug[col][j]; // Вычитаем.
        }
    }
    vector<vector<Frac>> Binv(m, vector<Frac>(m)); // B^{-1}.
    for (int i = 0; i < m; ++i)
        for (int j = 0; j < m; ++j)
            Binv[i][j] = aug[i][m + j]; // Правая половина.

    // Строим таблицу.
    vector<vector<Frac>> tab(m + 1, vector<Frac>(n + 1, Frac(0, 1))); // Таблица.
    for (int i = 0; i < m; ++i) {    // A0 = B^{-1} b.
        Frac sum(0, 1);              // Сумма.
        for (int l = 0; l < m; ++l) sum = sum + Binv[i][l] * b[l]; // Умножаем.
        tab[i][0] = sum;             // x_{k0}.
    }
    for (int j = 1; j <= n; ++j) {   // A_j = B^{-1} A_j.
        for (int i = 0; i < m; ++i) {
            Frac sum(0, 1);          // Сумма.
            for (int l = 0; l < m; ++l) sum = sum + Binv[i][l] * A[l][j - 1]; // Умножаем.
            tab[i][j] = sum;         // x_{kj}.
        }
    }

    auto computeDeltas = [&]() {     // Пересчёт оценок Delta_j (6.9).
        for (int j = 1; j <= n; ++j) { // По переменным.
            Frac zj(0, 1);           // z_j.
            for (int k = 0; k < m; ++k) zj = zj + tab[k][j] * c[basis[k]]; // Сумма по базису.
            tab[m][j] = zj - c[j - 1]; // Delta_j = z_j - c_j.
        }
        tab[m][0] = Frac(0, 1);      // В A0 нуль.
    };
    computeDeltas();                 // Начальные оценки.

    for (int j = 1; j <= n; ++j)     // Проверка двойственной допустимости.
        if (tab[m][j].isNeg()) {     // Если есть отрицательная оценка:
            res.status = "error";    // Базис не двойственно допустим.
            res.message = "Начальный базис не даёт Delta_j >= 0.";
            saveStep(res, tab, basis, c, -1, -1, res.message); // Сохраняем таблицу.
            return res;              // Выход.
        }

    const int MAX_ITER = 100;        // Ограничение итераций.
    for (int iter = 0; iter < MAX_ITER; ++iter) { // Цикл алгоритма.
        int r = -1;                  // Ведущая строка.
        Frac minVal(0, 1);           // Минимум.
        bool hasNeg = false;         // Есть ли отрицательные x_{k0}.
        for (int k = 0; k < m; ++k)  // Ищем x_{k0} < 0.
            if (tab[k][0].isNeg()) { // Нашли.
                if (!hasNeg || tab[k][0] < minVal) { // Самое отрицательное.
                    hasNeg = true; minVal = tab[k][0]; r = k; // Запоминаем.
                }
            }
        if (!hasNeg) {               // Все x_{k0} >= 0 => оптимум.
            res.ok = true;           // Успех.
            res.status = "optimal";  // Статус.
            res.message = "Оптимальный опорный план найден.";
            saveStep(res, tab, basis, c, -1, -1, res.message); // Финальная таблица.
            res.solution.assign(n, Frac(0, 1)); // Вектор x*.
            for (int k = 0; k < m; ++k) res.solution[basis[k]] = tab[k][0]; // Базисные компоненты.
            res.objective = Frac(0, 1); // Z.
            for (int j = 0; j < n; ++j) res.objective = res.objective + c[j] * res.solution[j]; // c^T x.
            return res;              // Возврат.
        }

        bool infeasible = false;     // Флаг теоремы 6.4.
        int badRow = -1;             // Проблемная строка.
        for (int k = 0; k < m; ++k)  // Ищем строку x_{k0}<0 и все x_{kj}>=0.
            if (tab[k][0].isNeg()) { // Кандидат.
                bool allNonNeg = true; // Все >= 0?
                for (int j = 1; j <= n; ++j)
                    if (tab[k][j].isNeg()) { allNonNeg = false; break; } // Нашли отрицательный.
                if (allNonNeg) { infeasible = true; badRow = k; break; } // Теорема 6.4.
            }
        if (infeasible) {            // Нет допустимых решений.
            res.ok = true;           // Корректное завершение.
            res.status = "infeasible"; // Статус.
            res.message = "Задача не имеет допустимых решений (Теорема 6.4, строка " + to_string(badRow + 1) + ").";
            saveStep(res, tab, basis, c, badRow, -1, res.message); // Таблица.
            return res;              // Возврат.
        }

        int s = -1;                  // Ведущий столбец.
        Frac bestRatio(0, 1);        // Лучшее отношение.
        bool foundCol = false;       // Нашли ли столбец.
        ostringstream ratioInfo;     // Текст для лога.
        ratioInfo << "Отношения |Delta_j/x_{rj}|: ";
        for (int j = 1; j <= n; ++j) // По столбцам.
            if (tab[r][j].isNeg()) { // Только x_{rj} < 0.
                Frac ratio = tab[m][j] / (-tab[r][j]); // |Delta_j / x_{rj}|.
                ratioInfo << "A" << j << ":" << ratio.str() << " "; // В лог.
                if (!foundCol || ratio < bestRatio) { // Минимум.
                    foundCol = true; bestRatio = ratio; s = j; // Запоминаем.
                }
            }
        if (!foundCol) {             // Защитная ветка.
            res.ok = true; res.status = "infeasible";
            res.message = "Нет x_{rj} < 0 в ведущей строке.";
            saveStep(res, tab, basis, c, r, -1, res.message);
            return res;
        }

        string expl = "Итерация " + to_string(iter + 1) +
                      ": ведущая строка " + to_string(r + 1) +
                      " (x_{k0}=" + tab[r][0].str() + "<0). " +
                      ratioInfo.str() +
                      "Вводим A" + to_string(s) +
                      ", выводим A" + to_string(basis[r] + 1) + ".";
        saveStep(res, tab, basis, c, r, s, expl); // Сохраняем шаг.

        Frac piv = tab[r][s];        // Ведущий элемент.
        for (int j = 0; j <= n; ++j) tab[r][j] = tab[r][j] / piv; // Делим строку.
        for (int i = 0; i <= m; ++i) { // Исключаем столбец.
            if (i == r) continue;    // Пропускаем ведущую.
            Frac factor = tab[i][s]; // Коэффициент.
            if (factor.isZero()) continue; // Ноль.
            for (int j = 0; j <= n; ++j)
                tab[i][j] = tab[i][j] - factor * tab[r][j]; // Вычитаем.
        }
        basis[r] = s - 1;            // Замена в базисе.
        computeDeltas();             // Пересчёт оценок.
    }

    res.status = "error";            // Если не сошлось.
    res.message = "Превышено максимальное число итераций.";
    return res;                      // Возврат.
}

// ===== ЭКРАНИРОВАНИЕ JSON =====
static string jsonEscape(const string& s) { // Делает строку безопасной для JSON.
    string out;                      // Результат.
    for (char c : s) {               // По символам.
        if (c == '"') out += "\\\""; // Кавычка.
        else if (c == '\\') out += "\\\\"; // Слэш.
        else if (c == '\n') out += "\\n";  // Перевод строки.
        else if (c == '\r') out += "\\r";  // Возврат каретки.
        else if (c == '\t') out += "\\t";  // Табуляция.
        else out += c;               // Остальное как есть.
    }
    return out;                      // Возврат.
}

// ===== РАЗБОР ЗАПРОСА =====
static SolveResult parseAndSolve(const string& body) { // Разбирает текст и запускает решатель.
    SolveResult errRes;              // Заготовка ошибки.
    istringstream iss(body);         // Поток.
    int m, n;                        // Размеры.
    if (!(iss >> m >> n)) { errRes.status = "error"; errRes.message = "Не удалось прочитать m n."; return errRes; } // Чтение размеров.
    string basisLine;                // Строка базиса.
    iss >> ws; getline(iss, basisLine); // Читаем строку базиса.
    vector<int> basis1;              // Номера столбцов.
    { stringstream bss(basisLine); string token; // Разбор по запятой.
      while (getline(bss, token, ',')) if (!token.empty()) basis1.push_back(stoi(token)); }
    vector<vector<Frac>> A(m, vector<Frac>(n)); // Матрица A.
    for (int i = 0; i < m; ++i)      // По строкам.
        for (int j = 0; j < n; ++j) { // По столбцам.
            string tok;              // Токен.
            if (!(iss >> tok)) { errRes.status = "error"; errRes.message = "Не хватает элементов A."; return errRes; } // Проверка.
            A[i][j] = parseFrac(tok); // Парсим.
        }
    vector<Frac> b(m);               // Вектор b.
    for (int i = 0; i < m; ++i) {    // Читаем b_i.
        string tok;                  // Токен.
        if (!(iss >> tok)) { errRes.status = "error"; errRes.message = "Не хватает элементов b."; return errRes; } // Проверка.
        b[i] = parseFrac(tok);       // Парсим.
    }
    vector<Frac> c(n);               // Вектор c.
    for (int j = 0; j < n; ++j) {    // Читаем c_j.
        string tok;                  // Токен.
        if (!(iss >> tok)) { errRes.status = "error"; errRes.message = "Не хватает элементов c."; return errRes; } // Проверка.
        c[j] = parseFrac(tok);       // Парсим.
    }
    return solveDualSimplex(m, n, A, b, c, basis1); // Запуск решателя.
}

// ===== СЕРИАЛИЗАЦИЯ В JSON =====
static string resultToJson(const SolveResult& r) { // Переводит результат в JSON.
    ostringstream os;                // Поток.
    os << "{";                       // Начало объекта.
    os << "\"ok\":" << (r.ok ? "true" : "false") << ","; // Флаг.
    os << "\"status\":\"" << jsonEscape(r.status) << "\","; // Статус.
    os << "\"message\":\"" << jsonEscape(r.message) << "\","; // Сообщение.
    os << "\"objective\":\"" << jsonEscape(r.objective.str()) << "\","; // Z_max.
    os << "\"solution\":[";          // Массив x*.
    for (size_t i = 0; i < r.solution.size(); ++i) { // По координатам.
        if (i) os << ",";            // Запятая.
        os << "\"" << jsonEscape(r.solution[i].str()) << "\""; // Значение.
    }
    os << "],\"steps\":[";           // Массив шагов.
    for (size_t s = 0; s < r.steps.size(); ++s) { // По шагам.
        if (s) os << ",";            // Запятая.
        const StepLog& st = r.steps[s]; // Шаг.
        os << "{";                   // Объект шага.
        os << "\"leadRow\":" << st.leadRow << ","; // Ведущая строка.
        os << "\"leadCol\":" << st.leadCol << ","; // Ведущий столбец.
        os << "\"explanation\":\"" << jsonEscape(st.explanation) << "\","; // Пояснение.
        os << "\"basis\":[";         // Базис.
        for (size_t i = 0; i < st.basis.size(); ++i) { if (i) os << ","; os << st.basis[i]; }
        os << "],\"c_basis\":[";     // C_баз.
        for (size_t i = 0; i < st.cBasis.size(); ++i) { if (i) os << ","; os << "\"" << jsonEscape(st.cBasis[i]) << "\""; }
        os << "],\"table\":[";       // Таблица.
        for (size_t i = 0; i < st.table.size(); ++i) { // По строкам.
            if (i) os << ",";        // Запятая.
            os << "[";               // Начало строки.
            for (size_t j = 0; j < st.table[i].size(); ++j) { // По ячейкам.
                if (j) os << ",";    // Запятая.
                os << "\"" << jsonEscape(st.table[i][j]) << "\""; // Значение.
            }
            os << "]";               // Конец строки.
        }
        os << "]}";                  // Конец объекта шага.
    }
    os << "]}";                      // Конец корневого объекта.
    return os.str();                 // Готовая строка.
}

// ===== HTML-СТРАНИЦА =====
static const string HTML_PAGE = R"HTML(<!DOCTYPE html>
<html lang="ru">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>Двойственный симплекс-метод (C++)</title>
<style>
  body { font-family: 'Segoe UI', Arial, sans-serif; background: #f4f6f9; color: #1f2937; margin: 0; padding: 20px; }
  .container { max-width: 1100px; margin: 0 auto; background: #fff; padding: 24px; border-radius: 12px; box-shadow: 0 4px 16px rgba(0,0,0,0.08); }
  h1 { font-size: 22px; margin-top: 0; }
  h2 { font-size: 18px; margin-top: 24px; border-bottom: 2px solid #e5e7eb; padding-bottom: 6px; }
  .controls { display: flex; gap: 12px; flex-wrap: wrap; align-items: center; margin-bottom: 16px; }
  label { font-weight: 600; font-size: 14px; }
  input[type=number], input[type=text] { padding: 6px 10px; border: 1px solid #d1d5db; border-radius: 6px; font-size: 14px; }
  button { padding: 8px 16px; border: none; border-radius: 6px; background: #2563eb; color: #fff; font-weight: 600; cursor: pointer; font-size: 14px; }
  button.secondary { background: #6b7280; }
  table.matrix { border-collapse: collapse; margin: 8px 0; width: 100%; }
  table.matrix th, table.matrix td { border: 1px solid #cbd5e1; padding: 6px 8px; text-align: center; font-size: 14px; }
  table.matrix th { background: #f1f5f9; }
  table.matrix input { width: 68px; text-align: center; border: 1px solid #e2e8f0; border-radius: 4px; padding: 4px; }
  .result-box { margin-top: 20px; padding: 16px; border-radius: 8px; background: #ecfdf5; border: 1px solid #10b981; }
  .result-box.error { background: #fef2f2; border-color: #ef4444; }
  .result-box.infeasible { background: #fffbeb; border-color: #f59e0b; }
  .step-card { margin-top: 18px; padding: 14px; border: 1px solid #e2e8f0; border-radius: 8px; background: #fafafa; }
  .step-expl { margin-bottom: 10px; font-size: 14px; color: #334155; }
  table.simplex { border-collapse: collapse; margin: 8px 0; background: #fff; }
  table.simplex th, table.simplex td { border: 1px solid #94a3b8; padding: 6px 10px; text-align: center; min-width: 56px; font-size: 14px; }
  table.simplex th { background: #e2e8f0; }
  .lead-row { background: #fef3c7 !important; }
  .lead-col { background: #dbeafe !important; }
  .lead-pivot { background: #fde68a !important; font-weight: 800; outline: 2px solid #b45309; }
  .delta-row { background: #f8fafc; font-weight: 700; }
  .basis-tag { font-weight: 700; color: #1d4ed8; }
</style>
</head>
<body>
<div class="container">
  <h1>Решение задач ЛП двойственным симплекс-методом</h1>
  <div class="controls">
    <label>m (ограничений): <input type="number" id="m" value="3" min="1" max="10"></label>
    <label>n (переменных): <input type="number" id="n" value="5" min="1" max="15"></label>
    <button class="secondary" onclick="rebuildInputs(false)">Обновить таблицы ввода</button>
    <button class="secondary" onclick="fillExample61()">Заполнить Пример 6.1</button>
    <button onclick="solveProblem()">Решить двойственным симплекс-методом</button>
  </div>
  <div id="inputArea"></div>
  <div id="outputArea"></div>
</div>
<script>
function rebuildInputs(loadExample) { // Строит поля ввода под m и n.
  const m = parseInt(document.getElementById('m').value) || 3; // m.
  const n = parseInt(document.getElementById('n').value) || 5; // n.
  let html = '<h2>Матрица A, вектор A0 = b и вектор c</h2>'; // Заголовок.
  html += '<table class="matrix"><thead><tr><th>Строка</th>'; // Начало таблицы.
  for (let j = 1; j <= n; j++) html += '<th>A' + j + '</th>'; // Столбцы A_j.
  html += '<th>A0 (b_i)</th></tr></thead><tbody>'; // Столбец b.
  for (let i = 1; i <= m; i++) { // Строки.
    html += '<tr><td><b>Огр. ' + i + '</b></td>'; // Номер строки.
    for (let j = 1; j <= n; j++) html += '<td><input type="text" id="a_' + i + '_' + j + '" value="0"></td>'; // a_ij.
    html += '<td><input type="text" id="b_' + i + '" value="0"></td></tr>'; // b_i.
  }
  html += '</tbody></table>'; // Конец A,b.
  html += '<h2>Вектор c</h2><table class="matrix"><thead><tr>'; // Заголовок c.
  for (let j = 1; j <= n; j++) html += '<th>c' + j + '</th>'; // c_j.
  html += '</tr></thead><tbody><tr>'; // Строка c.
  for (let j = 1; j <= n; j++) html += '<td><input type="text" id="c_' + j + '" value="0"></td>'; // Поля c.
  html += '</tr></tbody></table>'; // Конец c.
  html += '<h2>Начальный базис</h2><div class="controls"><label>Номера столбцов через запятую: '; // Заголовок базиса.
  let defBasis = []; // Базис по умолчанию.
  for (let i = 0; i < m; i++) defBasis.push(Math.min(i + Math.max(1, n - m + 1), n)); // Последние m столбцов.
  html += '<input type="text" id="basisInput" style="width:180px" value="' + defBasis.join(',') + '"></label></div>'; // Поле.
  document.getElementById('inputArea').innerHTML = html; // Обновляем DOM.
  if (loadExample) fillExample61(); // Заполняем пример при первой загрузке.
}

function fillExample61() { // Данные Примера 6.1.
  document.getElementById('m').value = 3; // m=3.
  document.getElementById('n').value = 5; // n=5.
  rebuildInputs(false); // Перестраиваем поля.
  const A = [[-2,-2,0,0,2],[-2,2,1,0,0],[-4,2,0,1,0]]; // Матрица A.
  const b = [-1,-2,-1]; // b.
  const c = [-1,-10,0,0,0]; // c.
  for (let i = 0; i < 3; i++) { // Заполняем A и b.
    for (let j = 0; j < 5; j++) document.getElementById('a_' + (i+1) + '_' + (j+1)).value = A[i][j];
    document.getElementById('b_' + (i+1)).value = b[i];
  }
  for (let j = 0; j < 5; j++) document.getElementById('c_' + (j+1)).value = c[j]; // Заполняем c.
  document.getElementById('basisInput').value = '3,4,5'; // Базис A3,A4,A5.
}

function solveProblem() { // Отправка задачи на C++.
  const m = parseInt(document.getElementById('m').value); // m.
  const n = parseInt(document.getElementById('n').value); // n.
  let lines = [m + ' ' + n, document.getElementById('basisInput').value.trim()]; // Две первые строки.
  for (let i = 1; i <= m; i++) { // Строки A.
    let row = [];
    for (let j = 1; j <= n; j++) row.push(document.getElementById('a_' + i + '_' + j).value.trim());
    lines.push(row.join(' '));
  }
  let bRow = []; for (let i = 1; i <= m; i++) bRow.push(document.getElementById('b_' + i).value.trim()); // b.
  lines.push(bRow.join(' '));
  let cRow = []; for (let j = 1; j <= n; j++) cRow.push(document.getElementById('c_' + j).value.trim()); // c.
  lines.push(cRow.join(' '));
  document.getElementById('outputArea').innerHTML = '<p>Вычисление на C++...</p>'; // Индикатор.
  fetch('/solve', { method: 'POST', headers: { 'Content-Type': 'text/plain;charset=utf-8' }, body: lines.join('\n') }) // POST.
    .then(r => r.json()).then(data => renderResult(data, n)) // Ответ.
    .catch(err => { document.getElementById('outputArea').innerHTML = '<div class="result-box error">Ошибка: ' + err + '</div>'; }); // Сетевая ошибка.
}

function renderResult(data, n) { // Отрисовка ответа.
  const out = document.getElementById('outputArea'); // Контейнер.
  let html = ''; // HTML.
  if (data.status === 'error') html += '<div class="result-box error"><b>Ошибка:</b> ' + data.message + '</div>'; // Ошибка.
  else if (data.status === 'infeasible') html += '<div class="result-box infeasible"><b>Нет допустимых решений:</b> ' + data.message + '</div>'; // Теорема 6.4.
  else if (data.status === 'optimal') html += '<div class="result-box"><b>Оптимум:</b> x* = (' + data.solution.join(', ') + '), Z_max = ' + data.objective + '</div>'; // Оптимум.
  if (data.steps) { // Если есть таблицы.
    html += '<h2>Симплекс-таблицы</h2>'; // Заголовок.
    data.steps.forEach((st, idx) => { // По шагам.
      html += '<div class="step-card"><div class="step-expl"><b>Шаг ' + idx + ':</b> ' + st.explanation + '</div>'; // Пояснение.
      html += '<table class="simplex"><thead><tr><th>№</th><th>Базис</th><th>C_баз</th><th>A0</th>'; // Шапка.
      for (let j = 1; j <= n; j++) html += '<th>A' + j + '</th>'; // A_j.
      html += '</tr></thead><tbody>'; // Конец шапки.
      for (let i = 0; i < st.table.length - 1; i++) { // Строки псевдоплана.
        const lr = (i === st.leadRow); // Ведущая строка?
        html += '<tr class="' + (lr ? 'lead-row' : '') + '"><td>' + (i+1) + '</td><td class="basis-tag">A' + (st.basis[i]+1) + '</td><td>' + (st.c_basis ? st.c_basis[i] : '') + '</td>'; // Первые ячейки.
        for (let j = 0; j <= n; j++) { // Ячейки.
          const lc = (j === st.leadCol); // Ведущий столбец?
          const pv = lr && lc; // Ведущий элемент?
          let cls = pv ? 'lead-pivot' : (lc ? 'lead-col' : ''); // Класс.
          let val = st.table[i][j]; if (pv) val = '"' + val + '"'; // Кавычки у ведущего.
          html += '<td class="' + cls + '">' + val + '</td>'; // Ячейка.
        }
        html += '</tr>'; // Конец строки.
      }
      html += '<tr class="delta-row"><td>—</td><td>Δ</td><td>—</td>'; // Строка Δ.
      for (let j = 0; j <= n; j++) html += '<td>' + st.table[st.table.length-1][j] + '</td>'; // Оценки.
      html += '</tr></tbody></table></div>'; // Конец таблицы.
    });
  }
  out.innerHTML = html; // Вставляем.
}
window.onload = () => rebuildInputs(true); // Старт.
</script></body></html>
)HTML";

// ===== ОТПРАВКА В СОКЕТ =====
static void sendAll(int sock, const string& data) { // Отправляет все байты.
    size_t total = 0;                // Отправлено.
    while (total < data.size()) {    // Пока не всё.
        int sent = send(sock, data.data() + total, (int)(data.size() - total), 0); // Отправляем.
        if (sent <= 0) break;        // Ошибка.
        total += sent;               // Увеличиваем.
    }
}

// ===== MAIN: HTTP-СЕРВЕР =====
int main() {
#ifdef _WIN32                        // Windows.
    WSADATA wsaData;                 // Данные Winsock.
    WSAStartup(MAKEWORD(2, 2), &wsaData); // Инициализация.
#endif
    int serverFd = (int)socket(AF_INET, SOCK_STREAM, 0); // TCP-сокет.
    if (serverFd < 0) { cerr << "socket failed\n"; return 1; } // Ошибка.
    int opt = 1;                     // Опция.
    setsockopt(serverFd, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt)); // Reuse.
    sockaddr_in addr{};              // Адрес.
    addr.sin_family = AF_INET;       // IPv4.
    addr.sin_addr.s_addr = INADDR_ANY; // Все интерфейсы.
    addr.sin_port = htons(8080);     // Порт 8080.
    if (bind(serverFd, (sockaddr*)&addr, sizeof(addr)) < 0) { cerr << "bind failed\n"; return 1; } // Bind.
    if (listen(serverFd, 10) < 0) { cerr << "listen failed\n"; return 1; } // Listen.
    cout << "Сервер запущен: http://localhost:8080\n"; // Сообщение.

    while (true) {                   // Цикл запросов.
        int clientFd = (int)accept(serverFd, nullptr, nullptr); // Принимаем.
        if (clientFd < 0) continue;  // Ошибка.
        string req;                  // Запрос.
        char buf[4096];              // Буфер.
        size_t headerEnd = string::npos; // Конец заголовков.
        size_t contentLength = 0;    // Длина тела.
        while (true) {               // Читаем заголовки.
            int nread = recv(clientFd, buf, sizeof(buf), 0); // Читаем.
            if (nread <= 0) break;   // Обрыв.
            req.append(buf, nread);  // Добавляем.
            headerEnd = req.find("\r\n\r\n"); // Ищем разделитель.
            if (headerEnd != string::npos) { // Нашли.
                string headers = req.substr(0, headerEnd); // Заголовки.
                transform(headers.begin(), headers.end(), headers.begin(), [](unsigned char c){ return (char)tolower(c); }); // Нижний регистр.
                size_t pos = headers.find("content-length:"); // Ищем длину.
                if (pos != string::npos) contentLength = stoull(headers.substr(pos + 15)); // Парсим.
                break;               // Выход.
            }
        }
        if (headerEnd != string::npos) { // Дочитываем тело.
            size_t bodyStart = headerEnd + 4; // Начало тела.
            while (req.size() < bodyStart + contentLength) { // Пока не хватает.
                int nread = recv(clientFd, buf, sizeof(buf), 0); // Читаем.
                if (nread <= 0) break; // Обрыв.
                req.append(buf, nread); // Добавляем.
            }
        }
        string method, path;         // Метод и путь.
        istringstream rss(req);      // Поток.
        rss >> method >> path;       // Извлекаем.
        string responseBody;         // Тело ответа.
        string contentType = "text/html; charset=utf-8"; // Тип по умолчанию.
        if (method == "GET" && (path == "/" || path == "/index.html")) { // Главная.
            responseBody = HTML_PAGE; // HTML.
        } else if (method == "POST" && path == "/solve") { // Решение.
            string body = (headerEnd != string::npos) ? req.substr(headerEnd + 4, contentLength) : ""; // Тело.
            responseBody = resultToJson(parseAndSolve(body)); // JSON.
            contentType = "application/json; charset=utf-8"; // Тип JSON.
        } else { responseBody = "Not Found"; contentType = "text/plain; charset=utf-8"; } // 404.
        ostringstream http;          // HTTP-ответ.
        http << "HTTP/1.1 200 OK\r\nContent-Type: " << contentType // Статус и тип.
             << "\r\nContent-Length: " << responseBody.size() // Длина.
             << "\r\nConnection: close\r\n\r\n" << responseBody; // Конец заголовков и тело.
        sendAll(clientFd, http.str()); // Отправляем.
        CLOSE_SOCKET(clientFd);      // Закрываем.
    }
    CLOSE_SOCKET(serverFd);          // Закрываем сервер (недостижимо).
#ifdef _WIN32
    WSACleanup();                    // Очистка Winsock.
#endif
    return 0;                        // Выход.
}