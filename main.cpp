#include <vector>                    // Подключаем std::vector для матриц и векторов.
#include <string>                    // Подключаем std::string для строк и JSON.
#include <sstream>                   // Подключаем строковые потоки для разбора и сборки JSON.
#include <numeric>                   // Подключаем std::gcd для сокращения дробей.
#include <algorithm>                 // Подключаем std::swap для перестановки строк.
#include <cstdlib>                   // Подключаем std::llabs для модуля long long.
#include <emscripten.h>              // Подключаем Emscripten для экспорта функции в JS.

using namespace std;                 // Используем пространство имён std.

struct Frac {                        // Структура точной рациональной дроби num/den.
    long long num;                   // Числитель дроби.
    long long den;                   // Знаменатель дроби, всегда положительный.

    Frac(long long n = 0, long long d = 1) { // Конструктор дроби со значениями по умолчанию 0/1.
        if (d < 0) {                 // Если знаменатель отрицательный,
            n = -n;                  // переносим минус в числитель,
            d = -d;                  // и делаем знаменатель положительным.
        }                            // Конец нормализации знака.
        if (n == 0) {                // Если числитель равен нулю,
            num = 0;                 // фиксируем числитель 0,
            den = 1;                 // и знаменатель 1.
        } else {                     // Иначе сокращаем дробь.
            long long g = std::gcd(std::llabs(n), d); // Находим НОД модуля числителя и знаменателя.
            num = n / g;             // Делим числитель на НОД.
            den = d / g;             // Делим знаменатель на НОД.
        }                            // Конец сокращения.
    }                                // Конец конструктора.

    bool isZero() const { return num == 0; } // Проверка, что дробь равна нулю.
    bool isNeg()  const { return num < 0;  } // Проверка, что дробь отрицательна.

    Frac operator+(const Frac& o) const { // Оператор сложения дробей.
        return Frac(num * o.den + o.num * den, den * o.den); // Приводим к общему знаменателю.
    }                                // Конец сложения.

    Frac operator-(const Frac& o) const { // Оператор вычитания дробей.
        return Frac(num * o.den - o.num * den, den * o.den); // Вычитаем с общим знаменателем.
    }                                // Конец вычитания.

    Frac operator*(const Frac& o) const { // Оператор умножения дробей.
        return Frac(num * o.num, den * o.den); // Перемножаем числители и знаменатели.
    }                                // Конец умножения.

    Frac operator/(const Frac& o) const { // Оператор деления дробей.
        return Frac(num * o.den, den * o.num); // Умножаем на обратную дробь.
    }                                // Конец деления.

    Frac operator-() const { return Frac(-num, den); } // Унарный минус меняет знак числителя.

    bool operator==(const Frac& o) const { return num == o.num && den == o.den; } // Проверка равенства.
    bool operator<(const Frac& o) const { return num * o.den < o.num * den; }     // Сравнение «меньше».
    bool operator>(const Frac& o) const { return o < *this; }                     // Сравнение «больше».

    string str() const {             // Строковое представление дроби.
        if (den == 1) return to_string(num); // Если знаменатель 1, выводим целое.
        return to_string(num) + "/" + to_string(den); // Иначе выводим «числитель/знаменатель».
    }                                // Конец строкового представления.
};                                   // Конец структуры Frac.

static Frac parseFrac(const string& s) { // Разбор строки в дробь: "1/2", "-3", "0.5".
    size_t slash = s.find('/');      // Ищем символ обыкновенной дроби.
    if (slash != string::npos) {     // Если найден,
        return Frac(stoll(s.substr(0, slash)), stoll(s.substr(slash + 1))); // Возвращаем a/b.
    }                                // Конец разбора обыкновенной дроби.
    size_t dot = s.find('.');        // Ищем десятичную точку.
    if (dot != string::npos) {       // Если число десятичное,
        long long den = 1;           // Начальный знаменатель.
        for (size_t i = dot + 1; i < s.size(); ++i) den *= 10; // Считаем 10^k по знакам после точки.
        string cleaned = s.substr(0, dot) + s.substr(dot + 1); // Убираем точку.
        return Frac(stoll(cleaned), den); // Возвращаем точную дробь.
    }                                // Конец разбора десятичного числа.
    return Frac(stoll(s), 1);        // Иначе парсим целое число.
}                                    // Конец parseFrac.

struct StepLog {                     // Лог одного шага/симплекс-таблицы.
    vector<vector<string>> table;    // Таблица (m+1) x (n+1): строки псевдоплана + строка Δ.
    vector<int> basis;               // Базисные столбцы в 0-based индексах.
    vector<string> cBasis;           // Значения C_баз для отображения.
    int leadRow = -1;                // Индекс ведущей строки, -1 если нет.
    int leadCol = -1;                // Индекс ведущего столбца, -1 если нет.
    string explanation;              // Текстовое пояснение шага.
};                                   // Конец StepLog.

struct SolveResult {                 // Результат решения задачи.
    bool ok = false;                 // Флаг корректного завершения.
    string status;                   // Статус: "optimal", "infeasible", "error".
    string message;                  // Текстовое сообщение.
    vector<StepLog> steps;           // Все сохранённые таблицы по шагам.
    vector<Frac> solution;           // Вектор оптимального плана x*.
    Frac objective = Frac(0, 1);     // Значение Z_max.
};                                   // Конец SolveResult.

static void saveStep(SolveResult& res, const vector<vector<Frac>>& tab,
                     const vector<int>& basis, const vector<Frac>& c,
                     int leadRow, int leadCol, const string& expl) { // Сохраняет снимок таблицы.
    StepLog log;                     // Создаём объект шага.
    log.basis = basis;               // Копируем базис.
    log.leadRow = leadRow;           // Запоминаем ведущую строку.
    log.leadCol = leadCol;           // Запоминаем ведущий столбец.
    log.explanation = expl;          // Запоминаем пояснение.
    int m = (int)basis.size();       // Число ограничений.
    int n = (int)c.size();           // Число переменных.
    log.table.assign(m + 1, vector<string>(n + 1)); // Выделяем строковые ячейки таблицы.
    for (int i = 0; i <= m; ++i)     // Проходим по строкам таблицы.
        for (int j = 0; j <= n; ++j) // Проходим по столбцам A0..An.
            log.table[i][j] = tab[i][j].str(); // Переводим дробь в строку.
    for (int k = 0; k < m; ++k)      // Проходим по базисным строкам.
        log.cBasis.push_back(c[basis[k]].str()); // Заполняем C_баз.
    res.steps.push_back(log);        // Добавляем шаг в результат.
}                                    // Конец saveStep.

static SolveResult solveDualSimplex(int m, int n, vector<vector<Frac>> A,
                                    vector<Frac> b, vector<Frac> c,
                                    vector<int> initBasis1Based) { // Основная функция метода.
    SolveResult res;                 // Создаём результат.
    if (m <= 0 || n <= 0) {          // Проверяем положительность размеров.
        res.status = "error";        // Статус ошибки.
        res.message = "m и n должны быть > 0."; // Сообщение.
        return res;                  // Возвращаем ошибку.
    }                                // Конец проверки размеров.
    if ((int)initBasis1Based.size() != m) { // Базис должен содержать m столбцов.
        res.status = "error";        // Статус ошибки.
        res.message = "Базис должен содержать m столбцов."; // Сообщение.
        return res;                  // Возвращаем ошибку.
    }                                // Конец проверки размера базиса.

    vector<int> basis(m);            // Базис в 0-based индексах.
    for (int i = 0; i < m; ++i) {    // Проходим по базисным позициям.
        int col = initBasis1Based[i] - 1; // Переводим 1-based в 0-based.
        if (col < 0 || col >= n) {   // Проверяем диапазон.
            res.status = "error";    // Ошибка.
            res.message = "Неверный номер базисного столбца."; // Сообщение.
            return res;              // Выход.
        }                            // Конец проверки диапазона.
        basis[i] = col;              // Сохраняем индекс.
        for (int j = 0; j < i; ++j)  // Проверяем уникальность.
            if (basis[j] == basis[i]) { // Если повтор,
                res.status = "error"; // ошибка.
                res.message = "Базисные столбцы повторяются."; // Сообщение.
                return res;          // Выход.
            }                        // Конец проверки уникальности.
    }                                // Конец формирования базиса.

    vector<vector<Frac>> aug(m, vector<Frac>(2 * m, Frac(0, 1))); // Расширенная матрица [B | I].
    for (int i = 0; i < m; ++i) {    // Заполняем B.
        for (int k = 0; k < m; ++k)  // По столбцам базиса.
            aug[i][k] = A[i][basis[k]]; // Копируем столбец B.
        aug[i][m + i] = Frac(1, 1);  // Ставим единицу на диагонали I.
    }                                // Конец формирования [B | I].
    for (int col = 0; col < m; ++col) { // Прямой ход Гаусса-Жордана.
        int pivotRow = -1;           // Ищем ненулевой ведущий элемент.
        for (int r = col; r < m; ++r) // По строкам начиная с текущей.
            if (!aug[r][col].isZero()) { // Если элемент ненулевой,
                pivotRow = r;        // запоминаем строку,
                break;               // и выходим.
            }                        // Конец проверки элемента.
        if (pivotRow == -1) {        // Если столбец нулевой,
            res.status = "error";    // базис вырожден.
            res.message = "Базис вырожден (столбцы зависимы)."; // Сообщение.
            return res;              // Выход.
        }                            // Конец проверки вырожденности.
        if (pivotRow != col) swap(aug[pivotRow], aug[col]); // Переставляем строки.
        Frac div = aug[col][col];    // Берём ведущий элемент.
        for (int j = 0; j < 2 * m; ++j) // Нормируем строку.
            aug[col][j] = aug[col][j] / div; // Делим на ведущий элемент.
        for (int r = 0; r < m; ++r) { // Исключаем столбец из остальных строк.
            if (r == col) continue;  // Пропускаем ведущую строку.
            Frac factor = aug[r][col]; // Коэффициент исключения.
            if (factor.isZero()) continue; // Если ноль, пропускаем.
            for (int j = 0; j < 2 * m; ++j) // Вычитаем строку.
                aug[r][j] = aug[r][j] - factor * aug[col][j]; // Формула исключения.
        }                            // Конец исключения.
    }                                // Конец обращения B.
    vector<vector<Frac>> Binv(m, vector<Frac>(m)); // Выделяем B^{-1}.
    for (int i = 0; i < m; ++i)      // По строкам.
        for (int j = 0; j < m; ++j)  // По столбцам.
            Binv[i][j] = aug[i][m + j]; // Копируем правую половину.

    vector<vector<Frac>> tab(m + 1, vector<Frac>(n + 1, Frac(0, 1))); // Таблица (m+1) x (n+1).
    for (int i = 0; i < m; ++i) {    // Вычисляем A0 = B^{-1} b.
        Frac sum(0, 1);              // Аккумулятор суммы.
        for (int l = 0; l < m; ++l)  // По строкам B^{-1}.
            sum = sum + Binv[i][l] * b[l]; // Умножаем на b.
        tab[i][0] = sum;             // Записываем x_{k0}.
    }                                // Конец A0.
    for (int j = 1; j <= n; ++j) {   // Вычисляем A_j = B^{-1} A_j.
        for (int i = 0; i < m; ++i) { // По строкам.
            Frac sum(0, 1);          // Аккумулятор.
            for (int l = 0; l < m; ++l) // По строкам B^{-1}.
                sum = sum + Binv[i][l] * A[l][j - 1]; // Умножаем на A_j.
            tab[i][j] = sum;         // Записываем x_{kj}.
        }                            // Конец строки.
    }                                // Конец вычисления A_j.

    auto computeDeltas = [&]() {     // Лямбда пересчёта оценок Delta_j.
        for (int j = 1; j <= n; ++j) { // По переменным.
            Frac zj(0, 1);           // Аккумулятор z_j.
            for (int k = 0; k < m; ++k) // По базису.
                zj = zj + tab[k][j] * c[basis[k]]; // Суммируем x_{kj} * c_{basis[k]}.
            tab[m][j] = zj - c[j - 1]; // Delta_j = z_j - c_j.
        }                            // Конец цикла по j.
        tab[m][0] = Frac(0, 1);      // В столбце A0 строки оценок ставим 0.
    };                               // Конец лямбда-функции.
    computeDeltas();                 // Считаем начальные оценки.

    for (int j = 1; j <= n; ++j)     // Проверяем двойственную допустимость.
        if (tab[m][j].isNeg()) {     // Если есть Delta_j < 0,
            res.status = "error";    // базис не двойственно допустим.
            res.message = "Начальный базис не даёт Delta_j >= 0."; // Сообщение.
            saveStep(res, tab, basis, c, -1, -1, res.message); // Сохраняем таблицу.
            return res;              // Выход.
        }                            // Конец проверки.

    const int MAX_ITER = 100;        // Ограничение числа итераций.
    for (int iter = 0; iter < MAX_ITER; ++iter) { // Основной цикл.
        int r = -1;                  // Ведущая строка.
        Frac minVal(0, 1);           // Минимальное x_{k0}.
        bool hasNeg = false;         // Есть ли отрицательные x_{k0}.
        for (int k = 0; k < m; ++k)  // Ищем x_{k0} < 0.
            if (tab[k][0].isNeg()) { // Если отрицательное,
                if (!hasNeg || tab[k][0] < minVal) { // и самое отрицательное,
                    hasNeg = true;   // отмечаем,
                    minVal = tab[k][0]; // сохраняем минимум,
                    r = k;           // и строку.
                }                    // Конец обновления.
            }                        // Конец проверки.
        if (!hasNeg) {               // Если все x_{k0} >= 0,
            res.ok = true;           // решение оптимально.
            res.status = "optimal";  // Статус.
            res.message = "Оптимальный опорный план найден."; // Сообщение.
            saveStep(res, tab, basis, c, -1, -1, res.message); // Финальная таблица.
            res.solution.assign(n, Frac(0, 1)); // Инициализируем x* нулями.
            for (int k = 0; k < m; ++k) // Заполняем базисные компоненты.
                res.solution[basis[k]] = tab[k][0]; // x_{i_k} = x_{k0}.
            res.objective = Frac(0, 1); // Начинаем считать Z.
            for (int j = 0; j < n; ++j) // Суммируем c_j * x_j.
                res.objective = res.objective + c[j] * res.solution[j]; // Добавляем слагаемое.
            return res;              // Возвращаем оптимум.
        }                            // Конец ветки оптимальности.

        bool infeasible = false;     // Флаг теоремы 6.4.
        int badRow = -1;             // Проблемная строка.
        for (int k = 0; k < m; ++k)  // Ищем строку x_{k0}<0 и все x_{kj}>=0.
            if (tab[k][0].isNeg()) { // Если x_{k0} < 0,
                bool allNonNeg = true; // предполагаем все x_{kj} >= 0.
                for (int j = 1; j <= n; ++j) // Проверяем строку.
                    if (tab[k][j].isNeg()) { // Если есть отрицательный,
                        allNonNeg = false; // условие нарушено.
                        break;       // Выходим.
                    }                // Конец проверки.
                if (allNonNeg) {     // Если все >= 0,
                    infeasible = true; // задача неразрешима.
                    badRow = k;      // Запоминаем строку.
                    break;           // Выходим.
                }                    // Конец проверки.
            }                        // Конец проверки строки.
        if (infeasible) {            // Если теорема 6.4 сработала,
            res.ok = true;           // завершаем корректно.
            res.status = "infeasible"; // Статус.
            res.message = "Задача не имеет допустимых решений (Теорема 6.4, строка " +
                          to_string(badRow + 1) + ")."; // Сообщение.
            saveStep(res, tab, basis, c, badRow, -1, res.message); // Таблица.
            return res;              // Возвращаем результат.
        }                            // Конец ветки неразрешимости.

        int s = -1;                  // Ведущий столбец.
        Frac bestRatio(0, 1);        // Лучшее отношение.
        bool foundCol = false;       // Нашли ли столбец.
        ostringstream ratioInfo;     // Текст отношений для лога.
        ratioInfo << "Отношения |Delta_j/x_{rj}|: "; // Заголовок.
        for (int j = 1; j <= n; ++j) // По столбцам.
            if (tab[r][j].isNeg()) { // Только x_{rj} < 0.
                Frac ratio = tab[m][j] / (-tab[r][j]); // |Delta_j / x_{rj}|.
                ratioInfo << "A" << j << ":" << ratio.str() << " "; // В лог.
                if (!foundCol || ratio < bestRatio) { // Если минимальное,
                    foundCol = true; // отмечаем,
                    bestRatio = ratio; // сохраняем,
                    s = j;           // и столбец.
                }                    // Конец обновления.
            }                        // Конец проверки.
        if (!foundCol) {             // Защитная ветка.
            res.ok = true;           // Завершаем.
            res.status = "infeasible"; // Статус.
            res.message = "Нет x_{rj} < 0 в ведущей строке."; // Сообщение.
            saveStep(res, tab, basis, c, r, -1, res.message); // Таблица.
            return res;              // Выход.
        }                            // Конец защитной ветки.

        string expl = "Итерация " + to_string(iter + 1) +
                      ": ведущая строка " + to_string(r + 1) +
                      " (x_{k0}=" + tab[r][0].str() + "<0). " +
                      ratioInfo.str() +
                      "Вводим A" + to_string(s) +
                      ", выводим A" + to_string(basis[r] + 1) + "."; // Пояснение шага.
        saveStep(res, tab, basis, c, r, s, expl); // Сохраняем шаг.

        Frac piv = tab[r][s];        // Ведущий элемент.
        for (int j = 0; j <= n; ++j) // Делим ведущую строку.
            tab[r][j] = tab[r][j] / piv; // Новая строка.
        for (int i = 0; i <= m; ++i) { // Исключаем столбец s.
            if (i == r) continue;    // Пропускаем ведущую строку.
            Frac factor = tab[i][s]; // Коэффициент.
            if (factor.isZero()) continue; // Если ноль, пропускаем.
            for (int j = 0; j <= n; ++j) // Вычитаем.
                tab[i][j] = tab[i][j] - factor * tab[r][j]; // Симплекс-преобразование.
        }                            // Конец исключения.
        basis[r] = s - 1;            // Заменяем базисный столбец.
        computeDeltas();             // Пересчитываем оценки.
    }                                // Конец основного цикла.

    res.status = "error";            // Если итерации кончились,
    res.message = "Превышено максимальное число итераций."; // сообщаем.
    return res;                      // Возвращаем результат.
}                                    // Конец solveDualSimplex.

static string jsonEscape(const string& s) { // Экранирование строки для JSON.
    string out;                      // Результат.
    for (char c : s) {               // По символам.
        if (c == '"') out += "\\\""; // Экранируем кавычку.
        else if (c == '\\') out += "\\\\"; // Экранируем слэш.
        else if (c == '\n') out += "\\n";  // Экранируем перевод строки.
        else if (c == '\r') out += "\\r";  // Экранируем возврат каретки.
        else if (c == '\t') out += "\\t";  // Экранируем табуляцию.
        else out += c;               // Остальное как есть.
    }                                // Конец цикла.
    return out;                      // Возвращаем строку.
}                                    // Конец jsonEscape.

static SolveResult parseAndSolve(const string& body) { // Разбор запроса и запуск решателя.
    SolveResult errRes;              // Заготовка ошибки.
    istringstream iss(body);         // Поток по телу запроса.
    int m, n;                        // Размеры.
    if (!(iss >> m >> n)) {          // Читаем m и n.
        errRes.status = "error";     // Ошибка.
        errRes.message = "Не удалось прочитать m n."; // Сообщение.
        return errRes;               // Выход.
    }                                // Конец чтения размеров.
    string basisLine;                // Строка базиса.
    iss >> ws;                       // Пропускаем пробелы.
    getline(iss, basisLine);         // Читаем строку базиса.
    vector<int> basis1;              // Номера базисных столбцов.
    {                                // Локальный блок разбора.
        stringstream bss(basisLine); // Поток по строке базиса.
        string token;                // Токен.
        while (getline(bss, token, ',')) // Разделяем по запятой.
            if (!token.empty()) basis1.push_back(stoi(token)); // Добавляем номер.
    }                                // Конец разбора базиса.
    vector<vector<Frac>> A(m, vector<Frac>(n)); // Матрица A.
    for (int i = 0; i < m; ++i)      // По строкам.
        for (int j = 0; j < n; ++j) { // По столбцам.
            string tok;              // Токен.
            if (!(iss >> tok)) {     // Если не хватает,
                errRes.status = "error"; // ошибка.
                errRes.message = "Не хватает элементов A."; // Сообщение.
                return errRes;       // Выход.
            }                        // Конец проверки.
            A[i][j] = parseFrac(tok); // Парсим элемент.
        }                            // Конец цикла.
    vector<Frac> b(m);               // Вектор b.
    for (int i = 0; i < m; ++i) {    // Читаем b.
        string tok;                  // Токен.
        if (!(iss >> tok)) {         // Если не хватает,
            errRes.status = "error"; // ошибка.
            errRes.message = "Не хватает элементов b."; // Сообщение.
            return errRes;           // Выход.
        }                            // Конец проверки.
        b[i] = parseFrac(tok);       // Парсим.
    }                                // Конец чтения b.
    vector<Frac> c(n);               // Вектор c.
    for (int j = 0; j < n; ++j) {    // Читаем c.
        string tok;                  // Токен.
        if (!(iss >> tok)) {         // Если не хватает,
            errRes.status = "error"; // ошибка.
            errRes.message = "Не хватает элементов c."; // Сообщение.
            return errRes;           // Выход.
        }                            // Конец проверки.
        c[j] = parseFrac(tok);       // Парсим.
    }                                // Конец чтения c.
    return solveDualSimplex(m, n, A, b, c, basis1); // Запускаем метод.
}                                    // Конец parseAndSolve.

static string resultToJson(const SolveResult& r) { // Сериализация результата в JSON.
    ostringstream os;                // Поток для JSON.
    os << "{";                       // Начало объекта.
    os << "\"ok\":" << (r.ok ? "true" : "false") << ","; // Флаг.
    os << "\"status\":\"" << jsonEscape(r.status) << "\","; // Статус.
    os << "\"message\":\"" << jsonEscape(r.message) << "\","; // Сообщение.
    os << "\"objective\":\"" << jsonEscape(r.objective.str()) << "\","; // Z_max.
    os << "\"solution\":[";          // Массив x*.
    for (size_t i = 0; i < r.solution.size(); ++i) { // По координатам.
        if (i) os << ",";            // Запятая.
        os << "\"" << jsonEscape(r.solution[i].str()) << "\""; // Значение.
    }                                // Конец массива x*.
    os << "],\"steps\":[";           // Массив шагов.
    for (size_t s = 0; s < r.steps.size(); ++s) { // По шагам.
        if (s) os << ",";            // Запятая.
        const StepLog& st = r.steps[s]; // Текущий шаг.
        os << "{";                   // Объект шага.
        os << "\"leadRow\":" << st.leadRow << ","; // Ведущая строка.
        os << "\"leadCol\":" << st.leadCol << ","; // Ведущий столбец.
        os << "\"explanation\":\"" << jsonEscape(st.explanation) << "\","; // Пояснение.
        os << "\"basis\":[";         // Массив базиса.
        for (size_t i = 0; i < st.basis.size(); ++i) { // По базису.
            if (i) os << ",";        // Запятая.
            os << st.basis[i];       // Индекс.
        }                            // Конец базиса.
        os << "],\"c_basis\":[";     // Массив C_баз.
        for (size_t i = 0; i < st.cBasis.size(); ++i) { // По C_баз.
            if (i) os << ",";        // Запятая.
            os << "\"" << jsonEscape(st.cBasis[i]) << "\""; // Значение.
        }                            // Конец C_баз.
        os << "],\"table\":[";       // Двумерный массив таблицы.
        for (size_t i = 0; i < st.table.size(); ++i) { // По строкам.
            if (i) os << ",";        // Запятая.
            os << "[";               // Начало строки.
            for (size_t j = 0; j < st.table[i].size(); ++j) { // По ячейкам.
                if (j) os << ",";    // Запятая.
                os << "\"" << jsonEscape(st.table[i][j]) << "\""; // Значение ячейки.
            }                        // Конец строки.
            os << "]";               // Конец строки.
        }                            // Конец таблицы.
        os << "]}";                  // Конец объекта шага.
    }                                // Конец шагов.
    os << "]}";                      // Конец корневого объекта.
    return os.str();                 // Возвращаем JSON.
}                                    // Конец resultToJson.

extern "C" {                         // Экспортируем C-функцию для вызова из JS.

EMSCRIPTEN_KEEPALIVE                 // Не удалять функцию при оптимизации.
char* solve_cstr(const char* body) { // Принимает текст запроса, возвращает JSON.
    static string out;               // Статическая строка живёт между вызовами.
    out = resultToJson(parseAndSolve(string(body))); // Решаем и сериализуем.
    return const_cast<char*>(out.c_str()); // Возвращаем указатель на строку.
}                                    // Конец solve_cstr.

}                                    // Конец extern "C".
