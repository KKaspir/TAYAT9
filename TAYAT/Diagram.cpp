#include "Diagram.h"
#include "Tree.h"
#include "SemNode.h"
#include <iostream>
#include <cstdlib>

using std::string;

// ----------------- Конструктор -----------------
Diagram::Diagram(Scanner* scanner) : sc(scanner), curTok(0), curLex() {
    pushTok.clear();
    pushLex.clear();

    // Создаём корневую область (глобальную)
    if (!Tree::Root) {
        Tree::Root = new Tree(nullptr, nullptr);
        Tree::Cur = Tree::Root;
    }
    else {
        Tree::Cur = Tree::Root;
    }
}

// ----------------- Работа с лексемами -----------------
int Diagram::nextToken() {
    if (!pushTok.empty()) {
        int t = pushTok.back(); pushTok.pop_back();
        string lx = pushLex.back(); pushLex.pop_back();
        curTok = t; curLex = lx;
        return curTok;
    }
    string lex;
    curTok = sc->getNextLex(lex);
    curLex = lex;
    return curTok;
}

int Diagram::peekToken() {
    int t = nextToken();
    pushBack(t, curLex);
    return t;
}

void Diagram::pushBack(int tok, const string& lex) {
    pushTok.push_back(tok);
    pushLex.push_back(lex);
}

void Diagram::error(const std::string& msg) {
    auto [line, col] = sc->getLineCol();
    std::cerr << "Ошибка синтаксиса: " << msg;
    if (!curLex.empty()) std::cerr << " (лексема '" << curLex << "')";
    std::cerr << std::endl << "(строка " << line << ", столбец " << col << ")" << std::endl;
    std::cin.get();
    std::exit(1);
}



// ----------------- Вспомогательные -----------------
// Прочитать LValue chain: consumes tokens and returns base identifier (first id).
// Предполагает что следующий токен — TYPE_ID (не делает peek).
static std::string parseLValueBase(Diagram* diag) {
    std::string base = diag->curLex;
    int t = diag->peekToken();
    while (t == TYPE_POINT) {
        diag->nextToken(); // consume '.'
        t = diag->nextToken(); // should be ID
        if (t != TYPE_ID) diag->error("ожидался идентификатор после '.'");
        // we ignore subsequent field names here; semantic checking of fields requires class info
        t = diag->peekToken();
    }
    return base;
}

// ----------------- Точка входа -----------------
void Diagram::ParseProgram() {
    Program();
    if (Tree::Root == nullptr) {
        std::cout << "DEBUG: Tree::Root is nullptr! Не могу напечатать дерево.\n";
    }
    else {
        Tree::printTree(Tree::Root);
    }

    std::cout << "\n--- РАЗБОР ЗАВЕРШЕН ---\n";
}

// ----------------- Program -> TopDecl* -----------------
void Diagram::Program() {
    int t = peekToken();
    while (t == TYPE_VOID || t == TYPE_INT || t == TYPE_SHORT || t == TYPE_LONG ||
        t == TYPE_LONGLONG || t == TYPE_CLASS || t == TYPE_ID) {
        TopDecl();
        t = peekToken();
    }

    if (t != TYPE_END) error("ожидался конец программы");
}

// ----------------- TopDecl -> Function | VarDecl | ClassDecl -----------------
void Diagram::TopDecl() {
    int t = peekToken();

    if (t == TYPE_VOID)
        Function();
    else if (t == TYPE_CLASS)
        ClassDecl();
    else if (t == TYPE_INT || t == TYPE_SHORT || t == TYPE_LONG ||
        t == TYPE_LONGLONG || t == TYPE_ID)
        VarDecl();
    else
        error("ожидалось объявление функции, класса или переменной");
}

// ----------------- Function -> 'void' IDENT '(' ')' Block -----------------
void Diagram::Function() {
    int t = nextToken(); // void
    if (t != TYPE_VOID) error("ожидалось 'void' для функции");

    t = nextToken();
    if (t != TYPE_ID && t != TYPE_MAIN) error("ожидалось имя функции (IDENT или main)");
    std::string funcName = curLex;
    auto [line, col] = sc->getLineCol();

    // 1. Семантика: Добавить функцию в текущей области (глобальная)
    // Используем DT_SCOPE для узла, который будет иметь вложенную область
    Tree* funcNode = Tree::semInclude(funcName, DATA_TYPE::DT_FUNCT, line, col);

    // 2. Установить текущую функцию (для семантики возвращаемых значений)
    Tree::currentFunction = funcNode;

    // 3. Парсинг '('
    t = nextToken();
    if (t != TYPE_LEFT_BRACKET) error("ожидалась '(' после имени функции");

    // 4. Войти в область функции (ОБЛАСТЬ ДОЛЖНА БЫТЬ ОТКРЫТА ПЕРЕД ПАРАМЕТРАМИ!)
    // Это гарантирует, что параметры (VarDecl) будут добавлены в таблицу символов этой функции.
    Tree::semEnterBlock(funcName, line, col);

    // 5. Парсинг списка параметров и сбор их типов
    std::vector<DATA_TYPE> paramTypes;
    ParamList(paramTypes); // Разбор параметров (int a, float b)

    // СЕМАНТИКА: Сохранение типов параметров в узле функции (если ваша структура SemNode это поддерживает)
    // funcNode->n->ParameterTypes = paramTypes; 

    // 6. Парсинг ')'
    t = nextToken();
    if (t != TYPE_RIGHT_BRACKET) error("ожидалась ')' после списка параметров");

    // 7. Парсинг тела функции
    Block();

    // 8. Выход из области функции
    Tree::semExitBlock();
}

// ----------------- ClassDecl -> 'class' IDENT '{' ClassBody '}' ';'? -----------------
void Diagram::ClassDecl() {
    int t = nextToken();
    if (t != TYPE_CLASS) error("ожидалось ключевое слово 'class'");

    t = nextToken();
    if (t != TYPE_ID) error("ожидалось имя класса");
    string className = curLex;

    auto [line, col] = sc->getLineCol();
    Tree::semInclude(className, DATA_TYPE::DT_SCOPE, line, col);

    t = nextToken();
    if (t != TYPE_LEFT_BRACE) error("ожидалась '{' после имени класса");

    // Входим в область класса (чтобы объявления полей/functions попали внутрь)
    Tree::semEnterBlock(className, line, col);
    ClassBody();
    Tree::semExitBlock();

    t = nextToken();
    if (t != TYPE_RIGHT_BRACE) error("ожидалась '}' после тела класса");

    t = peekToken();
    if (t == TYPE_SEMICOLON) nextToken(); // optional semicolon
}

// ----------------- ClassBody -> ( VarDecl | Function )* -----------------
void Diagram::ClassBody() {
    int t = peekToken();
    while (t != TYPE_RIGHT_BRACE && t != TYPE_END) {
        if (t == TYPE_INT || t == TYPE_SHORT || t == TYPE_LONG ||
            t == TYPE_LONGLONG || t == TYPE_ID)
            VarDecl();
        else if (t == TYPE_VOID)
            Function();
        else
            error("ожидалось объявление переменной или функции в теле класса");
        t = peekToken();
    }
}

// ----------------- VarDecl -> Type IdInitList ';' -----------------
void Diagram::VarDecl() {
    int t = nextToken();
    if (!(t == TYPE_INT || t == TYPE_SHORT || t == TYPE_LONG ||
        t == TYPE_LONGLONG || t == TYPE_ID))
        error("ожидался тип переменной");
    std::string typeLexem = curLex;
    // определим DATA_TYPE для семантики (простейшее сопоставление)
    DATA_TYPE dtype = DT_INT;
    if (t == TYPE_SHORT) dtype = DT_SHORT_INT;
    else if (t == TYPE_LONG) dtype = DT_LONG_INT;
    else if (t == TYPE_LONGLONG) dtype = DT_LONGLONG_INT;
    else if (t == TYPE_INT) dtype = DT_INT;
    else if (t == TYPE_ID) {
        // 1. Ищем класс по имени типа ('c2')
        auto [line, col] = sc->getLineCol();
        Tree* classNode = Tree::semGetClass(typeLexem, line, col); // <-- Вызов 1: "c2"

        if (!classNode) {
            // Если semGetClass не завершил программу, это означает, что
            // нам нужно завершить ее здесь, чтобы не допустить
            // дальнейших ошибочных вызовов.
            Tree::semError("Неизвестный тип данных класса", typeLexem, line, col);
        }
        // Если класс 'c2' НЕ НАЙДЕН (например, если ClassDecl не сработал), 
        // ТОГДА Tree::semGetClass("c2") вызывает semError и завершает программу.

        // Если класс 'c2' НАЙДЕН:
        // 2. Устанавливаем тип
        dtype = DT_CLASS_INSTANCE;
    }

    // Список инициализаций
    // функция IdInit будет использовать dtype из лексемы — передадим через поле curLexType
    DATA_TYPE curTypeForIdInit = dtype;
    IdInitList(curTypeForIdInit);
    int t2 = nextToken();
    if (t2 != TYPE_SEMICOLON) error("ожидалась ';' после объявления переменной");
}

// ----------------- IdInitList -> IdInit (',' IdInit)* -----------------
void Diagram::IdInitList(DATA_TYPE dtype) {
    IdInit(dtype);
    int t = peekToken();
    while (t == TYPE_COMMA) {
        nextToken(); // ','
        IdInit(dtype);
        t = peekToken();
    }
}

// ----------------- IdInit -> IDENT [= Expr] -----------------
void Diagram::IdInit(DATA_TYPE dtype) {
    int t = nextToken();
    if (t != TYPE_ID) error("ожидался идентификатор");
    string varName = curLex;
    auto [line, col] = sc->getLineCol();

    // добавить переменную в текущую область с типом curTypeForIdInit
    Tree::semInclude(varName, dtype, line, col);

    // опциональная инициализация
    t = peekToken();
    if (t == TYPE_EVAL || t == TYPE_PLUSEQ || t == TYPE_MINUSEQ || t == TYPE_MULEQ ||
        t == TYPE_DIVEQ || t == TYPE_MODEQ || t == TYPE_BITANDEQ || t == TYPE_BITOREQ ||
        t == TYPE_BITXOREQ || t == TYPE_SHIFTLEFTEQ || t == TYPE_SHIFTRIGHTEQ) {
        nextToken(); // съесть оператор
        Expr();
    }
}

// ----------------- Block -> '{' BlockItems '}' -----------------
void Diagram::Block() {
    int t = nextToken();
    if (t != TYPE_LEFT_BRACE) error("ожидалась '{' для начала блока");

    BlockItems();

    t = nextToken();
    if (t != TYPE_RIGHT_BRACE) error("ожидалась '}' для конца блока");
}

// ----------------- BlockItems -> ( VarDecl | Stmt )* -----------------
void Diagram::BlockItems() {
    int t = peekToken();

    while (t != TYPE_RIGHT_BRACE && t != TYPE_END) {

        if (t == TYPE_INT || t == TYPE_SHORT || t == TYPE_LONG || t == TYPE_LONGLONG) {
            // Однозначно объявление переменной
            VarDecl();
        }
        else if (t == TYPE_ID) {
            // Неоднозначность: "MyClass obj;" (VarDecl) ИЛИ "obj = 5;" (Stmt)

            // 1. Считываем первый токен (ID)
            nextToken();
            string firstLex = curLex;
            int firstTok = curTok;

            // 2. Смотрим (peek) на второй токен
            int t2 = peekToken();

            // 3. Возвращаем первый токен (ID) обратно в поток
            pushBack(firstTok, firstLex);

            // 4. Принимаем решение
            if (t2 == TYPE_ID) {
                // Последовательность: ID ID ... (например, MyClass obj)
                VarDecl();
            }
            else {
                // Последовательность: ID =, ID (, ID ., ID ; и т.д.
                Stmt();
            }
        }
        else {
            // Все остальное (if, {, ;, ...) — это Stmt
            Stmt();
        }

        t = peekToken();
    }
}

// ----------------- ExprList -> Expr (',' Expr)* -----------------
void Diagram::ExprList() {
    Expr();
    int t = peekToken();
    while (t == TYPE_COMMA) {
        nextToken(); // ,
        Expr();
        t = peekToken();
    }
}

// ----------------- CallExpr -> IDENT ('.' IDENT)* '(' [ExprList] ')' -----------------
void Diagram::CallExpr() {
    // Предполагаем, что ID и возможные .id уже прочитаны (curLex содержит последний прочитанный id)

    int t = peekToken();
    if (t == TYPE_LEFT_BRACKET) {
        nextToken(); // '('
        t = peekToken();
        if (t != TYPE_RIGHT_BRACKET) ExprList();
        t = nextToken();
        if (t != TYPE_RIGHT_BRACKET) error("ожидалась ')' после аргументов функции");
    }
}

// ----------------- Stmt -> ';' | Block | Assign | IfStmt | ExprStmt -----------------
void Diagram::Stmt() {
    int t = peekToken();

    if (t == TYPE_SEMICOLON) { nextToken(); return; }
    if (t == TYPE_LEFT_BRACE) {
        auto [line, col] = sc->getLineCol();

        // 1. Вход в новую область (с именем "[BLOCK]")
        Tree::semEnterBlock("[BLOCK]", line, col);

        // 2. Вызов Block для синтаксического разбора '{' BlockItems '}'
        Block();

        // 3. Выход из области
        Tree::semExitBlock();

        return;
    }
    if (t == TYPE_IF) { IfStmt(); return; }

    if (t == TYPE_ID) {
        // --- Сбор LValue-цепочки ---

        // Вектор для хранения всей цепочки идентификаторов (e.g., {"c", "c_1", "t"})
        std::vector<std::string> lvalueChain;

        nextToken(); // consume first IDENT
        std::string baseId = curLex;
        lvalueChain.push_back(baseId); // Добавляем первый идентификатор (e.g., "c")

        // Проверяем, является ли это просто вызовом функции без цепочки полей (e.g., func(1, 2))
        if (peekToken() == TYPE_LEFT_BRACKET) {
            Call(baseId);
            t = nextToken();
            if (t != TYPE_SEMICOLON) error("ожидалась ';' после вызова функции");
            return;
        }

        int t2 = peekToken();

        // Возможная цепочка полей (e.g., .c_1.t)
        while (t2 == TYPE_POINT) {
            nextToken(); // consume '.'
            int t3 = nextToken();
            if (t3 != TYPE_ID) error("ожидался идентификатор после '.'");

            // Сохраняем следующий идентификатор в цепочке
            lvalueChain.push_back(curLex);

            t2 = peekToken();
        }

        // --- Семантическая проверка LValue и присваивание ---
        if (t2 == TYPE_EVAL || t2 == TYPE_PLUSEQ || t2 == TYPE_MINUSEQ ||
            t2 == TYPE_MULEQ || t2 == TYPE_DIVEQ || t2 == TYPE_MODEQ ||
            t2 == TYPE_BITANDEQ || t2 == TYPE_BITOREQ || t2 == TYPE_BITXOREQ ||
            t2 == TYPE_SHIFTLEFTEQ || t2 == TYPE_SHIFTRIGHTEQ) {

            auto [line, col] = sc->getLineCol();

            // ВАЖНОЕ ИЗМЕНЕНИЕ: Вызываем новую функцию для проверки всей цепочки
            // Если lvalueChain.size() == 1, semControlLValueChain проверяет обычную переменную.
            // Если lvalueChain.size() > 1, она проверяет цепочку доступа к членам класса.
            Tree::semControlLValueChain(lvalueChain, line, col);

            // Assign(baseId); // Мы больше не можем использовать только baseId,
            // поскольку Assign должна знать, какой элемент в цепочке присваивается.
            // Нужно передавать всю цепочку или ее последний элемент.
            // Для простоты примера, предположим, что Assign умеет работать с последним элементом цепочки.

            // Вызываем Assign с полной цепочкой для корректной семантической обработки
            Assign(lvalueChain);
            return;
        }

        // --- Вызов функции (если после цепочки стоит '(') ---
        if (t2 == TYPE_LEFT_BRACKET) {

            // Если была цепочка (e.g., obj.method()), то последний элемент цепочки — это метод
            std::string functId = lvalueChain.back();

            auto [line, col] = sc->getLineCol();

            // Если цепочка состоит из одного элемента (func(..)), то это baseId
            // Если цепочка состоит из >1 элемента (obj.method(..)), то semGetFunct должен
            // уметь проверять, является ли 'method' методом класса 'obj'.
            // Поскольку ваш semGetFunct не поддерживает проверку методов, мы временно
            // используем его для проверки только функции (как было).

            if (lvalueChain.size() == 1) {
                Tree::semGetFunct(baseId, line, col);
            }
            else {
                // TODO: Здесь должна быть специальная логика для проверки вызова метода.
                // В текущей реализации предполагаем, что это ошибка, если цепочка > 1.
                error("вызов метода класса пока не поддерживается");
            }

            CallExpr();
            t2 = nextToken();
            if (t2 != TYPE_SEMICOLON) error("ожидалась ';' после вызова функции");
            return;
        }

        error("неизвестный оператор или неверный синтаксис выражения");
    }

    // выражение (начинается не с id) — например (Expr);
    Expr();
    t = nextToken();
    if (t != TYPE_SEMICOLON) error("ожидалась ';' после выражения");
}

// ----------------- Assign (после проверки имени) -----------------
void Diagram::Assign(const std::vector<std::string>& lvalueChain) {
    auto [line, col] = sc->getLineCol();

    // 1. Проверяем и потребляем оператор присваивания
    int t = nextToken(); // оператор присваивания (мы ранее peek-или)
    if (!(t == TYPE_EVAL || t == TYPE_PLUSEQ || t == TYPE_MINUSEQ || t == TYPE_MULEQ ||
        t == TYPE_DIVEQ || t == TYPE_MODEQ || t == TYPE_BITANDEQ || t == TYPE_BITOREQ ||
        t == TYPE_BITXOREQ || t == TYPE_SHIFTLEFTEQ || t == TYPE_SHIFTRIGHTEQ))
        error("ожидался оператор присваивания");

    Expr();

    // 3. Ожидаем завершающую точку с запятой
    int t2 = nextToken();
    if (t2 != TYPE_SEMICOLON) error("ожидалась ';' после оператора присваивания");
}



// ----------------- IfStmt -> 'if' '(' Expr ')' Stmt [ 'else' Stmt ] -----------------
void Diagram::IfStmt() {
    int t = nextToken();
    if (t != TYPE_IF) error("ожидалось 'if'");
    t = nextToken();
    if (t != TYPE_LEFT_BRACKET) error("ожидалась '(' после if");
    auto [line, col] = sc->getLineCol();
    Expr();
    if (!Tree::isScalarType(LastExprType)) {
        Tree::semError("Условие оператора 'if' должно иметь скалярный тип (например, int, bool)",
            "", line, col);
    }
    t = nextToken();
    if (t != TYPE_RIGHT_BRACKET) error("ожидалась ')' после условия if");

    // проверка: условие должно быть выражением, семантика типа условного выражения
    // (у нас нет полного определения типов в Expr, но можно добавить проверку позже)

    Stmt();

    // else
    t = peekToken();
    if (t == TYPE_ELSE) {
        nextToken();
        Stmt();
    }
}

// ----------------- Expr -> Rel ( ('==' | '!=') Rel )* -----------------
// В этой реализации при встрече IDENT проверяем, что он объявлен (var или function — в зависимости от контекста)
void Diagram::Expr() {
    // Вызываем правило более высокого приоритета (Bit), которое включает в себя сложение
    Bit(); // <--- ИСПРАВЛЕНО: Вызываем Bit() вместо Prim()

    int t = peekToken();
    while (t == TYPE_EQ || t == TYPE_UNEQ) {
        nextToken();
        Bit(); // <--- ИСПРАВЛЕНО: Вызываем Bit() вместо Add()
        t = peekToken();
    }
}

// ----------------- Prim -> IDENT | CONST | '(' Expr ')' -----------------
void Diagram::Prim() {
    int t = nextToken();
    if (t == TYPE_ID) {
        // возможно вызов функции или использование переменной
        string id = curLex;
        int t2 = peekToken();
        // собрать возможную цепочку через точки
        while (t2 == TYPE_POINT) {
            nextToken(); // '.'
            t2 = nextToken();
            if (t2 != TYPE_ID) error("ожидался идентификатор после '.'");
            t2 = peekToken();
        }
        if (t2 == TYPE_LEFT_BRACKET) {
            // функция — проверяем наличие
            auto [line, col] = sc->getLineCol();
            Tree::semGetFunct(id, line, col);
            // разбор аргументов
            nextToken(); // '('
            t2 = peekToken();
            if (t2 != TYPE_RIGHT_BRACKET) ExprList();
            t2 = nextToken();
            if (t2 != TYPE_RIGHT_BRACKET) error("ожидалась ')' после аргументов функции");
            return;
        }
        else {
            // используется как переменная — проверить объявление
            auto [line, col] = sc->getLineCol();
            Tree::semGetVar(id, line, col);
            return;
        }
    }
    if (t == CONST_DEC || t == CONST_HEX) return;
    if (t == TYPE_LEFT_BRACKET) {
        Expr();
        t = nextToken();
        if (t != TYPE_RIGHT_BRACKET) error("ожидалась ')' в выражении");
        return;
    }
    error("ожидался идентификатор, константа или скобки");
}

void Diagram::ParamDecl(std::vector<DATA_TYPE>& paramTypes) {
    // ИСПРАВЛЕНИЕ: Объявление переменной 'type'
    DATA_TYPE type;

    // 1. Парсинг типа (например, int, float, struct A)
    int t_type = nextToken(); // Читаем токен типа: 'int'

    if (t_type == TYPE_INT) {
        type = DT_INT;
    }
    else if (t_type == TYPE_LONG) {
        type = DT_LONG_INT;
    }
    else {
        error("ожидался тип данных для параметра");
        return;
    }

    // 2. Парсинг идентификатора
    int t = nextToken();
    if (t != TYPE_ID) {
        // Теперь, если здесь будет ошибка, она не будет говорить, что ожидался 'int',
        // а будет говорить, что ожидался идентификатор.
        error("ожидался идентификатор параметра");
        return;
    }
    std::string id = curLex;

    auto [line, col] = sc->getLineCol();

    //  СЕМАНТИКА: Проверка уникальности в текущей области (для параметров)
    if (Tree::dupControl(Tree::Cur, id)) {
        Tree::semError("Параметр с именем '" + id + "' уже объявлен", id, line, col);
    }

    // 3. Включение в таблицу символов
    Tree::semInclude(id, type, line, col);

    // 4. Добавление типа в список
    paramTypes.push_back(type);
}

// Diagram.cpp

void Diagram::ParamList(std::vector<DATA_TYPE>& paramTypes) {
    int t = peekToken();

    // 1. Проверяем, не пуст ли список
    if (t == TYPE_RIGHT_BRACKET) {
        // Пустой список параметров (например, func())
        return;
    }

    // 2. Парсинг первого параметра
    ParamDecl(paramTypes);

    // 3. Парсинг остальных параметров через запятую
    while (peekToken() == TYPE_COMMA) {
        nextToken(); // Съедаем запятую ','

        // Если после запятой стоит ')' или конец файла, это ошибка.
        t = peekToken();
        if (t == TYPE_RIGHT_BRACKET || t == TYPE_END) {
            error("ожидалось объявление параметра после запятой");
            return;
        }

        ParamDecl(paramTypes); // Парсим следующий параметр
    }

    // После ParamList() вызывающая функция (например, FuncDecl) должна проверить и 
    // потребить закрывающую скобку ')'
}

int Diagram::ArgList() {
    int argCount = 0;

    // Проверка на пустой список аргументов (например, func())
    if (peekToken() == TYPE_RIGHT_BRACKET) {
        return 0;
    }

    // 1. Парсинг первого аргумента
    Expr(); // Парсим выражение аргумента (например, '1')
    argCount++;

    // 2. Парсинг остальных аргументов через запятую
    while (peekToken() == TYPE_COMMA) {
        nextToken(); // Съедаем ','
        Expr();
        argCount++;
    }

    return argCount;
}


void Diagram::Call(const std::string& funcName) {
    // Предполагается, что IDENT (имя функции) уже потреблено.
    auto [line, col] = sc->getLineCol();

    // 1. СЕМАНТИКА: Поиск функции
    Tree* funcNode = Tree::semGetFunct(funcName, line, col);

    if (!funcNode) {
        // Ошибка уже обработана в semGetFunct
        // Продолжаем синтаксический разбор, чтобы не ломать парсер.
    }

    // 2. Парсинг '('
    int t = nextToken();
    if (t != TYPE_LEFT_BRACKET) error("ожидалась '(' для вызова функции");

    // 3. Парсинг и подсчет аргументов
    int actualArgs = ArgList();

    // 4. Парсинг ')'
    t = nextToken();
    if (t != TYPE_RIGHT_BRACKET) error("ожидалась ')' после аргументов");

    // 5. СЕМАНТИКА: Проверка числа аргументов
    // ФОРМАЛЬНЫЕ АРГУМЕНТЫ (ожидаемые):
    // Количество параметров равно числу переменных в симтабе узла функции.
    int expectedArgs = 0;
    if (funcNode) {
        // Мы используем sym_tab узла функции для подсчета формальных параметров.
        // ПРИМЕЧАНИЕ: Это работает только если вы храните ПАРАМЕТРЫ в sym_tab узла функции!
        expectedArgs = funcNode->sym_tab.size();
    }

    if (actualArgs != expectedArgs) {
        Tree::semError("Несовпадение числа аргументов. Ожидалось " +
            std::to_string(expectedArgs) + ", получено " +
            std::to_string(actualArgs),
            funcName, line, col);
    }
}


// ----------------- BitXor -> BitAnd ('^' BitAnd)* -----------------
void Diagram::Bit() {
    Rel();
    int t = peekToken();
    while (t == TYPE_BITOR || t == TYPE_BITAND || t == TYPE_BITXOR || t == TYPE_BITNOT || t == TYPE_BITOREQ || t == TYPE_BITANDEQ || t == TYPE_BITXOREQ) {
        nextToken();
        Rel();
        t = peekToken();
    }
}

// ----------------- Rel -> Shift ( ('<' | '<=' | '>' | '>=') Shift )* -----------------
void Diagram::Rel() {
    Shift();
    int t = peekToken();
    while (t == TYPE_LESS || t == TYPE_LESSOREQ || t == TYPE_MORE || t == TYPE_MOREOREQ) {
        nextToken();
        Shift();
        t = peekToken();
    }
}

// ----------------- Shift -> Add ( ('<<' | '>>') Add )* -----------------
void Diagram::Shift() {
    Add();
    int t = peekToken();
    while (t == TYPE_SHIFTLEFT || t == TYPE_SHIFTRIGHT) {
        nextToken();
        Add();
        t = peekToken();
    }
}

// ----------------- Add -> Mul ( ('+' | '-') Mul )* -----------------
void Diagram::Add() {
    Mul(); // <--- ИСПРАВЛЕНО: Вызываем Mul() вместо Prim()

    // Предполагаем, что существуют TYPE_PLUS и TYPE_MINUS для '+' и '-'
    while (peekToken() == TYPE_PLUS || peekToken() == TYPE_MINUS) {
        nextToken(); // Съедаем оператор '+' или '-'
        Mul(); // <--- ИСПРАВЛЕНО: Вызываем Mul() вместо Prim()
    }
}

// ----------------- Mul -> Unary ( ('*' | '/' | '%') Unary )* -----------------
void Diagram::Mul() {
    Unary();
    int t = peekToken();
    while (t == TYPE_MUL || t == TYPE_DIV || t == TYPE_MOD) {
        nextToken();
        Unary();
        t = peekToken();
    }
}

// ----------------- Unary -> ('+' | '-' | '~')? Prim -----------------
void Diagram::Unary() {
    int t = peekToken();
    if (t == TYPE_PLUS || t == TYPE_MINUS || t == TYPE_BITNOT) nextToken();
    Prim();
}