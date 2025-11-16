#include "Tree.h"
#include "SemNode.h"
#include <iostream>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <algorithm>
#include <vector>
#include <functional>

// Статические поля
Tree* Tree::Root = nullptr;
Tree* Tree::Cur = nullptr;
bool Tree::interpretationEnabled = true;
bool Tree::debug = true;
Tree* Tree::currentFunction = nullptr;

// ---- Ошибки ----
void Tree::semError(const std::string& msg, const std::string& id, int line, int col) {
    std::cerr << "Семантическая ошибка: " << msg;
    if (!id.empty()) std::cerr << " (около '" << id << "')";
    if (line > 0) std::cerr << " в строке " << line << ", колонка " << col;
    std::cerr << std::endl;
    std::exit(EXIT_FAILURE);
}

void Tree::interpError(const std::string& msg, const std::string& id, int line, int col) {
    std::cerr << "Ошибка интерпретации: " << msg;
    if (!id.empty()) std::cerr << " (около '" << id << "')";
    if (line > 0) std::cerr << " в строке " << line << ", колонка " << col;
    std::cerr << std::endl;
    std::exit(EXIT_FAILURE);
}

void Tree::printLogicalOp(const std::string& op, const SemNode& left, const SemNode& right, const SemNode& result, int line, int col) {
    if (!debug || !interpretationEnabled) return;
    std::ostringstream oss;
    oss << "Логическая операция: " << (left.Value.v_bool ? "true" : "false") << " " << op << " "
        << (right.Value.v_bool ? "true" : "false") << " = " << (result.Value.v_bool ? "true" : "false");
    printDebugInfo(oss.str(), line, col);
}

void Tree::printUnaryOp(const std::string& op, const SemNode& operand, const SemNode& result, int line, int col) {
    if (!debug || !interpretationEnabled) return;
    std::ostringstream oss;
    oss << "Унарная операция: " << op << (operand.DataType == DT_BOOL ? (operand.Value.v_bool ? "true" : "false") : std::to_string(operand.Value.v_int32))
        << " => " << (result.DataType == DT_BOOL ? (result.Value.v_bool ? "true" : "false") : std::to_string(result.Value.v_int32));
    printDebugInfo(oss.str(), line, col);
}

void Tree::printTypeConversionWarning(DATA_TYPE from, DATA_TYPE to, const std::string& context, const std::string& id, int line, int col) {
    if (!debug) return;
    std::ostringstream oss;
    oss << "Предупреждение: неявное приведение типов (" << from << " -> " << to << ") в контексте " << context;
    if (!id.empty()) oss << " около '" << id << "'";
    printDebugInfo(oss.str(), line, col);
}




// ---- Конструктор / деструктор ----
Tree::Tree(SemNode* node, Tree* up) : n(node), Up(up), Left(nullptr), Right(nullptr) {
    if (Root == nullptr) {
        Root = this;
        Cur = this;
    }
}

Tree::~Tree() {
    if (n) delete n;
    if (Left) { delete Left; Left = nullptr; }
    if (Right) { delete Right; Right = nullptr; }
}

// ---- Добавление узлов ----
void Tree::setLeft(SemNode* Data) {
    Tree* newNode = new Tree(Data, this);
    if (!Left) {
        Left = newNode;
    }
    else {
        Tree* p = Left;
        while (p->Right) p = p->Right;
        p->Right = newNode;
        newNode->Up = this;
    }
}

void Tree::setRight(SemNode* Data) {
    Tree* newNode = new Tree(Data, Up);
    newNode->Right = Right;
    Right = newNode;
    newNode->Up = Up;
}

Tree* Tree::findUpOneLevel(Tree* From, const std::string& id) {
    if (!From) return nullptr;

    // ИСПРАВЛЕНИЕ: Ищем объявление (SemNode*) в sym_tab текущего узла.
    auto it = From->sym_tab.find(id);

    if (it != From->sym_tab.end()) {
        // Мы нашли SemNode*. Поскольку semGetFunct ожидает Tree*,
        // и объявление находится в этой области, вернем сам узел области.
        // Дальнейший поиск и проверка типа будут выполнены в semGetFunct.

        // ВАЖНО: Мы должны вернуть Tree*, содержащий объявление. 
        // В данной структуре это сам 'From'.
        return From;
    }

    return nullptr;
}

Tree* Tree::findVarUp(Tree* From, const std::string& id) {
    Tree* cur = From;
    while (cur) {
        // Проверяем, существует ли идентификатор в sym_tab текущего узла
        if (cur->sym_tab.count(id)) {
            // Найдено! Возвращаем узел области видимости, в которой он объявлен.
            return cur;
        }
        // Поднимаемся к родительской области
        cur = cur->Up;
    }
    return nullptr;
}

// Новая/Восстановленная функция для поиска дочерних узлов (функций/классов)
// по иерархии UP.
Tree* Tree::findNodeUp(Tree* From, const std::string& id) {
    Tree* cur = From;
    while (cur) {
        Tree* found = findUpOneLevel(cur, id);
        if (found) return found;
        cur = cur->Up;
    }
    return nullptr;
}

bool Tree::dupControl(Tree* Addr, const std::string& a) {
    return findUpOneLevel(Addr, a) != nullptr;
}

Tree* Tree::findNodeInScope(Tree* classNode, const std::string& id) {
    if (!classNode) {
        return nullptr;
    }
    
    // Ищем объявление (SemNode*) в sym_tab указанного узла класса.
    auto it = classNode->sym_tab.find(id);
    
    if (it != classNode->sym_tab.end()) {
        // Мы нашли члена. Возвращаем узел класса, который его содержит.
        // Дальнейшая логика будет искать информацию о члене в sym_tab этого узла.
        return classNode; 
    }
    
    return nullptr;
}

// ---- Семантика ----
// Tree.cpp

Tree* Tree::semInclude(const std::string& id, DATA_TYPE dtype, int line, int col) {
    // 1. Проверка на повторное объявление
    if (Cur->sym_tab.count(id)) {
        semError("идентификатор уже объявлен в этой области", id, line, col);
        return nullptr;
    }

    // 2. Создание узла семантики (SemNode)
    SemNode* node = new SemNode();
    node->Lexem = id;
    node->DataType = dtype;
    node->line = line;
    node->col = col;
    // ... (остальные поля SemNode) ...

    // 3. ДОБАВЛЕНИЕ В ТАБЛИЦУ СИМВОЛОВ
    Cur->sym_tab[id] = node;

    // 4. ЛОГИКА ДЛЯ ФУНКЦИЙ И КЛАССОВ (Создание узла области)
    if (dtype == DT_FUNCT || dtype == DT_SCOPE) {

        // 4a. Создаем новый Tree* узел для этой области (класс или функция)
        Tree* scopeNode = new Tree(node, Cur);

        // 4b. Добавляем его в список дочерних элементов текущей области
        Cur->child.push_back(scopeNode);

        // 4c. ЛОГИКА ДЛЯ ФУНКЦИИ (УДАЛЕНА ПРОМЕЖУТОЧНАЯ BODY_SCOPE)
        if (dtype == DT_FUNCT) {
            // Для функции, скорее всего, вам нужно будет создать дочерний узел
            // в другом месте (например, в semEnterBlock) или использовать этот scopeNode
            // как область для параметров и тела. 
            // Для упрощения, мы просто возвращаем scopeNode.
        }

        // 4d. Возвращаем узел области (Tree*)
        return scopeNode;
    }

    // 5. ЛОГИКА ДЛЯ ПЕРЕМЕННЫХ (DT_INT, DT_CLASS_INSTANCE и т.д.)
    else {
        // Переменная просто добавлена в sym_tab. Возвращаем текущую область (Cur).
        return Cur;
    }
}

Tree* Tree::semIncludeConstant(const std::string& a, DATA_TYPE t, const std::string& value, int line, int col) {
    Tree* node = semInclude(a, t, line, col);
    if (node && node->n) {
        node->n->hasValue = true;
        try {
            if (t == DT_BOOL) {
                node->n->Value.v_bool = (value == "true");
            }
            else {
                long long val = std::stoll(value, nullptr, 0);
                switch (t) {
                case DT_SHORT_INT: node->n->Value.v_int16 = static_cast<int16_t>(val); break;
                case DT_INT:       node->n->Value.v_int32 = static_cast<int32_t>(val); break;
                case DT_LONG_INT:  node->n->Value.v_int64 = static_cast<int64_t>(val); break;
                default: break;
                }
            }
        }
        catch (const std::exception& e) {
            semError("неверный формат константы: " + std::string(e.what()), a, line, col);
        }
    }
    return node;
}

// ---- Вход/выход в блок ----
Tree* Tree::semEnterBlock(const std::string& blockId, int line, int col) {
    SemNode* anonNode = new SemNode();
    anonNode->Lexem = blockId; // Имя для отладки
    anonNode->DataType = DT_SCOPE;
    anonNode->line = line;
    anonNode->col = col;

    // 2. Создание нового дочернего узла Tree
    Tree* newScope = new Tree(anonNode, Cur);

    // 3. Связывание нового узла с родительским узлом
    Cur->child.push_back(newScope);

    // 4. Обновление текущего указателя
    Cur = newScope;

    return Cur;
}

void Tree::semExitBlock() {
    if (!Cur) semError("текущая область не установлена при SemExitBlock");
    if (!Cur->Up) semError("попытка выйти из корневой области");
    Cur = Cur->Up;
}

// ---- Переменные и функции ----
Tree* Tree::semGetVar(const std::string& a, int line, int col) {
    Tree* scopeNode = findVarUp(Cur, a);

    // 2. Проверка существования
    if (!scopeNode) {
        semError("отсутствует описание идентификатора", a, line, col);
        return nullptr;
    }


    // 3. Получаем SemNode* для проверки типа
    // Мы уверены, что 'a' существует в sym_tab узла scopeNode.
    SemNode* varInfo = scopeNode->sym_tab.at(a);

    // 4. Проверка типа: не должна быть функцией или классом
    if (varInfo->DataType == DT_SCOPE || varInfo->DataType == DT_FUNCT) {
        semError("идентификатор является функцией или областью, а не переменной", a, line, col);
        return nullptr;
    }

    // Возвращаем узел области видимости, в которой была найдена переменная.
    // Парсер будет использовать scopeNode для дальнейшей работы.
    return scopeNode;
}


Tree* Tree::semGetFunct(const std::string& a, int line, int col) {
    Tree* foundScopeNode = findNodeUp(Cur, a);

    if (!foundScopeNode) {
        semError("отсутствует описание функции", a, line, col);
        return nullptr;
    }

    SemNode* functNode = foundScopeNode->sym_tab[a];

    if (functNode->DataType != DT_FUNCT) {
        semError("идентификатор не является функцией", a, line, col);
        return nullptr;
    }

    return foundScopeNode; // Или funcNode, если он доступен
}

// ---- Управление параметрами ----
void Tree::semSetParam(Tree* Addr, int n) {
    if (!Addr || !Addr->n) semError("SemSetParam: неверный адрес функции");
    Addr->n->Param = n;
}

void Tree::semSetParamTypes(Tree* Addr, const std::vector<DATA_TYPE>& types) {
    if (!Addr || !Addr->n) semError("SemSetParamTypes: неверный адрес функции");
    Addr->n->ParamTypes = types;
    Addr->n->Param = static_cast<int>(types.size());
}

void Tree::semControlParamTypes(Tree* Addr, const std::vector<DATA_TYPE>& argTypes, int line, int col) {
    if (!Addr || !Addr->n) semError("SemControlParamTypes: неверный адрес функции");
    const auto& formal = Addr->n->ParamTypes;
    if (formal.size() != argTypes.size()) semError("неверное число параметров у функции", Addr->n->id, line, col);
    for (size_t i = 0; i < formal.size(); ++i) {
        bool formalIsInt = (formal[i] == DT_INT || formal[i] == DT_SHORT_INT || formal[i] == DT_LONG_INT);
        bool argIsInt = (argTypes[i] == DT_INT || argTypes[i] == DT_SHORT_INT || argTypes[i] == DT_LONG_INT);
        if (!(formalIsInt && argIsInt) && formal[i] != argTypes[i])
            semError("несоответствие типов параметров у функции", Addr->n->id, line, col);
    }
}
// ---- Присваивание переменной ----
void Tree::setVarValue(const std::string& name, const SemNode& value, int line, int col) {
    Tree* varNode = Cur->semGetVar(name, line, col);

    if (!value.hasValue) {
        interpError("попытка присвоить неинициализированное значение", name, line, col);
    }

    if (canImplicitCast(value.DataType, varNode->n->DataType)) {
        SemNode converted = castToType(value, varNode->n->DataType, line, col);
        varNode->n->Value = converted.Value;
        varNode->n->hasValue = true;
        printAssignment(name, converted, line, col);
    }
    else {
        semError("несовместимые типы при присваивании", name, line, col);
    }
}

SemNode Tree::getVarValue(const std::string& name, int line, int col) {
    Tree* varNode = Cur->semGetVar(name, line, col);
    if (!varNode->n->hasValue)
        semError("использование неинициализированной переменной", name, line, col);
    return *(varNode->n);
}

// ---- Вызов функции ----
void Tree::executeFunctionCall(const std::string& funcName, const std::vector<SemNode>& args, int line, int col) {
    Tree* funcNode = Cur->semGetFunct(funcName, line, col);

    std::vector<DATA_TYPE> argTypes;
    for (const auto& arg : args) argTypes.push_back(arg.DataType);

    funcNode->semControlParamTypes(funcNode, argTypes, line, col);

    printFunctionCall(funcName, args, line, col);

    // Реальное выполнение тела функции можно добавить здесь
}

// ---- Арифметические операции ----
DATA_TYPE Tree::getMaxType(DATA_TYPE t1, DATA_TYPE t2) {
    if (t1 == DT_LONG_INT || t2 == DT_LONG_INT) return DT_LONG_INT;
    if (t1 == DT_INT || t2 == DT_INT) return DT_INT;
    return DT_SHORT_INT;
}

bool Tree::canImplicitCast(DATA_TYPE from, DATA_TYPE to) {
    bool fromInt = (from == DT_SHORT_INT || from == DT_INT || from == DT_LONG_INT);
    bool toInt = (to == DT_SHORT_INT || to == DT_INT || to == DT_LONG_INT);
    return (fromInt && toInt) || (from == DT_BOOL && to == DT_BOOL);
}

SemNode Tree::castToType(const SemNode& value, DATA_TYPE targetType, int line, int col, bool showWarning) {
    if (value.DataType == targetType) return value;

    SemNode result;
    result.DataType = targetType;
    result.hasValue = value.hasValue;

    if (!value.hasValue) return result;

    long long val = 0;
    switch (value.DataType) {
    case DT_SHORT_INT: val = value.Value.v_int16; break;
    case DT_INT:       val = value.Value.v_int32; break;
    case DT_LONG_INT:  val = value.Value.v_int64; break;
    case DT_BOOL:      val = value.Value.v_bool ? 1 : 0; break;
    default: break;
    }

    switch (targetType) {
    case DT_SHORT_INT: result.Value.v_int16 = static_cast<int16_t>(val); break;
    case DT_INT:       result.Value.v_int32 = static_cast<int32_t>(val); break;
    case DT_LONG_INT:  result.Value.v_int64 = static_cast<int64_t>(val); break;
    case DT_BOOL:
        if (value.DataType == DT_BOOL) result.Value.v_bool = value.Value.v_bool;
        else semError("недопустимое приведение целого типа к bool", "", line, col);
        break;
    default: semError("неизвестный тип для приведения", "", line, col);
    }

    return result;
}

SemNode Tree::executeArithmeticOp(const SemNode& left, const SemNode& right, const std::string& op, int line, int col) {
    if (!left.hasValue || !right.hasValue)
        semError("операция с неинициализированными значениями", "", line, col);

    if (left.DataType != right.DataType && debug)
        printTypeConversionWarning(left.DataType, right.DataType, "арифметическая операция", "", line, col);

    DATA_TYPE resultType = getMaxType(left.DataType, right.DataType);
    SemNode l = castToType(left, resultType, line, col);
    SemNode r = castToType(right, resultType, line, col);

    SemNode result;
    result.DataType = resultType;
    result.hasValue = true;

    switch (resultType) {
    case DT_SHORT_INT:
        if (op == "+") result.Value.v_int16 = l.Value.v_int16 + r.Value.v_int16;
        else if (op == "-") result.Value.v_int16 = l.Value.v_int16 - r.Value.v_int16;
        else if (op == "*") result.Value.v_int16 = l.Value.v_int16 * r.Value.v_int16;
        else if (op == "/") result.Value.v_int16 = l.Value.v_int16 / r.Value.v_int16;
        else if (op == "%") result.Value.v_int16 = l.Value.v_int16 % r.Value.v_int16;
        break;
    case DT_INT:
        if (op == "+") result.Value.v_int32 = l.Value.v_int32 + r.Value.v_int32;
        else if (op == "-") result.Value.v_int32 = l.Value.v_int32 - r.Value.v_int32;
        else if (op == "*") result.Value.v_int32 = l.Value.v_int32 * r.Value.v_int32;
        else if (op == "/") result.Value.v_int32 = l.Value.v_int32 / r.Value.v_int32;
        else if (op == "%") result.Value.v_int32 = l.Value.v_int32 % r.Value.v_int32;
        break;
    case DT_LONG_INT:
        if (op == "+") result.Value.v_int64 = l.Value.v_int64 + r.Value.v_int64;
        else if (op == "-") result.Value.v_int64 = l.Value.v_int64 - r.Value.v_int64;
        else if (op == "*") result.Value.v_int64 = l.Value.v_int64 * r.Value.v_int64;
        else if (op == "/") result.Value.v_int64 = l.Value.v_int64 / r.Value.v_int64;
        else if (op == "%") result.Value.v_int64 = l.Value.v_int64 % r.Value.v_int64;
        break;
    default: semError("неподдерживаемый тип для арифметической операции", "", line, col);
    }

    if (debug && interpretationEnabled)
        printArithmeticOp(op, l, r, result, line, col);

    return result;
}

// ---- Операции сравнения ----
SemNode Tree::executeComparisonOp(const SemNode& left, const SemNode& right, const std::string& op, int line, int col) {
    if (!left.hasValue || !right.hasValue)
        semError("операция с неинициализированными значениями", "", line, col);

    DATA_TYPE t = getMaxType(left.DataType, right.DataType);
    SemNode l = castToType(left, t, line, col);
    SemNode r = castToType(right, t, line, col);

    SemNode result;
    result.DataType = DT_BOOL;
    result.hasValue = true;

    switch (t) {
    case DT_SHORT_INT:
        if (op == "<")  result.Value.v_bool = l.Value.v_int16 < r.Value.v_int16;
        else if (op == "<=") result.Value.v_bool = l.Value.v_int16 <= r.Value.v_int16;
        else if (op == ">")  result.Value.v_bool = l.Value.v_int16 > r.Value.v_int16;
        else if (op == ">=") result.Value.v_bool = l.Value.v_int16 >= r.Value.v_int16;
        else if (op == "==") result.Value.v_bool = l.Value.v_int16 == r.Value.v_int16;
        else if (op == "!=") result.Value.v_bool = l.Value.v_int16 != r.Value.v_int16;
        break;
    case DT_INT:
        if (op == "<")  result.Value.v_bool = l.Value.v_int32 < r.Value.v_int32;
        else if (op == "<=") result.Value.v_bool = l.Value.v_int32 <= r.Value.v_int32;
        else if (op == ">")  result.Value.v_bool = l.Value.v_int32 > r.Value.v_int32;
        else if (op == ">=") result.Value.v_bool = l.Value.v_bool >= r.Value.v_int32;
        else if (op == "==") result.Value.v_bool = l.Value.v_int32 == r.Value.v_int32;
        else if (op == "!=") result.Value.v_bool = l.Value.v_int32 != r.Value.v_int32;
        else if (op == "!=") result.Value.v_bool = l.Value.v_int32 != r.Value.v_int32;
        break;
    case DT_LONG_INT:
        if (op == "<")  result.Value.v_bool = l.Value.v_int64 < r.Value.v_int64;
        else if (op == "<=") result.Value.v_bool = l.Value.v_bool <= r.Value.v_int64;
        else if (op == ">")  result.Value.v_bool = l.Value.v_int64 > r.Value.v_int64;
        else if (op == ">=") result.Value.v_bool = l.Value.v_int64 >= r.Value.v_int64;
        else if (op == "==") result.Value.v_bool = l.Value.v_int64 == r.Value.v_int64;
        else if (op == "!=") result.Value.v_bool = l.Value.v_int64 != r.Value.v_int64;
        break;
    default:
        semError("неподдерживаемый тип для операции сравнения", "", line, col);
    }

    //printComparisonOp(op, l, r, result, line, col);

    return result;
}

// // ---- Логические операции ----
// SemNode Tree::executeLogicalOp(const SemNode& left, const SemNode& right, const std::string& op, int line, int col) {
//     if (!left.hasValue || !right.hasValue)
//         semError("логическая операция с неинициализированными значениями", "", line, col);

//     if (left.DataType != TYPE_BOOL || right.DataType != TYPE_BOOL)
//         semError("логические операции поддерживаются только для типа bool", "", line, col);

//     SemNode result;
//     result.DataType = TYPE_BOOL;
//     result.hasValue = true;

//     if (op == "&&") result.Value.v_bool = left.Value.v_bool && right.Value.v_bool;
//     else if (op == "||") result.Value.v_bool = left.Value.v_bool || right.Value.v_bool;
//     else semError("неизвестная логическая операция", op, line, col);

//     if (debug && interpretationEnabled)
//         printLogicalOp(op, left, right, result, line, col);

//     return result;
// }

// // ---- Унарные операции ----
// SemNode Tree::executeUnaryOp(const SemNode& operand, const std::string& op, int line, int col) {
//     if (!operand.hasValue)
//         semError("унарная операция с неинициализированным значением", "", line, col);

//     SemNode result;
//     result.hasValue = true;

//     if (op == "-") {
//         if (operand.DataType == TYPE_SHORT_INT) {
//             result.DataType = TYPE_SHORT_INT;
//             result.Value.v_int16 = -operand.Value.v_int16;
//         } else if (operand.DataType == TYPE_INT) {
//             result.DataType = TYPE_INT;
//             result.Value.v_int32 = -operand.Value.v_int32;
//         } else if (operand.DataType == TYPE_LONG_INT) {
//             result.DataType = TYPE_LONG_INT;
//             result.Value.v_int64 = -operand.Value.v_int64;
//         } else semError("унарный минус неподдерживаем для данного типа", "", line, col);
//     } else if (op == "!") {
//         if (operand.DataType == TYPE_BOOL) {
//             result.DataType = TYPE_BOOL;
//             result.Value.v_bool = !operand.Value.v_bool;
//         } else semError("унарный ! поддерживается только для bool", "", line, col);
//     } else semError("неизвестная унарная операция", op, line, col);

//     if (debug && interpretationEnabled)
//         printUnaryOp(op, operand, result, line, col);

//     return result;
// }
// ---- Отладочные функции ----
void Tree::printDebugInfo(const std::string& message, int line, int col) {
    if (!debug || !interpretationEnabled) return;

    std::string context = "глобальная область";
    if (currentFunction && currentFunction->n && !currentFunction->n->id.empty()) {
        context = currentFunction->n->id;
    }
    else {
        Tree* cur = Cur;
        while (cur) {
            if (cur->n && cur->n->DataType == DT_FUNCT && !cur->n->id.empty()) {
                context = cur->n->id;
                break;
            }
            cur = cur->Up;
        }
    }

    std::cout << "DEBUG: [" << context << "]";
    if (line > 0) std::cout << " (строка " << line << ":" << col << ")";
    std::cout << " " << message << std::endl;
}

void Tree::printAssignment(const std::string& varName, const SemNode& value, int line, int col) {
    if (!debug || !interpretationEnabled) return;

    std::ostringstream oss;
    oss << "Присваивание: " << varName << " = ";

    if (value.hasValue) {
        switch (value.DataType) {
        case DT_SHORT_INT: oss << value.Value.v_int16 << " (short)"; break;
        case DT_INT:       oss << value.Value.v_int32 << " (int)"; break;
        case DT_LONG_INT:  oss << value.Value.v_int64 << " (long)"; break;
        case DT_BOOL:      oss << (value.Value.v_bool ? "true" : "false") << " (bool)"; break;
        default:             oss << "unknown"; break;
        }
    }
    else {
        oss << "неинициализирована";
    }

    printDebugInfo(oss.str(), line, col);
}

void Tree::printFunctionCall(const std::string& funcName, const std::vector<SemNode>& args, int line, int col) {
    if (!debug || !interpretationEnabled) return;

    std::ostringstream oss;
    oss << "Вызов функции: " << funcName << "(";
    for (size_t i = 0; i < args.size(); ++i) {
        if (i > 0) oss << ", ";
        if (args[i].hasValue) {
            switch (args[i].DataType) {
            case DT_SHORT_INT: oss << args[i].Value.v_int16 << " (short)"; break;
            case DT_INT:       oss << args[i].Value.v_int32 << " (int)"; break;
            case DT_LONG_INT:  oss << args[i].Value.v_int64 << " (long)"; break;
            case DT_BOOL:      oss << (args[i].Value.v_bool ? "true" : "false") << " (bool)"; break;
            default:             oss << "unknown"; break;
            }
        }
        else {
            oss << "неинициализирована";
        }
    }
    oss << ")";
    printDebugInfo(oss.str(), line, col);

    std::ostringstream oss2;
    oss2 << "|--> Начало выполнения тела функции " << funcName;
    printDebugInfo(oss2.str(), line, col);
}

void Tree::printArithmeticOp(const std::string& op, const SemNode& left, const SemNode& right, const SemNode& result, int line, int col) {
    if (!debug || !interpretationEnabled) return;

    std::ostringstream oss;
    oss << "Арифметическая операция: ";
    if (left.hasValue) {
        switch (left.DataType) {
        case DT_SHORT_INT: oss << left.Value.v_int16 << " (short)"; break;
        case DT_INT:       oss << left.Value.v_int32 << " (int)"; break;
        case DT_LONG_INT:  oss << left.Value.v_int64 << " (long)"; break;
        case DT_BOOL:      oss << (left.Value.v_bool ? "true" : "false") << " (bool)"; break;
        default:             oss << "unknown"; break;
        }
    }
    else oss << "неинициализирована";

    oss << " " << op << " ";

    if (right.hasValue) {
        switch (right.DataType) {
        case DT_SHORT_INT: oss << right.Value.v_int16 << " (short)"; break;
        case DT_INT:       oss << right.Value.v_int32 << " (int)"; break;
        case DT_LONG_INT:  oss << right.Value.v_int64 << " (long)"; break;
        case DT_BOOL:      oss << (right.Value.v_bool ? "true" : "false") << " (bool)"; break;
        default:             oss << "unknown"; break;
        }
    }
    else oss << "неинициализирована";

    oss << " = ";

    if (result.hasValue) {
        switch (result.DataType) {
        case DT_SHORT_INT: oss << result.Value.v_int16 << " (short)"; break;
        case DT_INT:       oss << result.Value.v_int32 << " (int)"; break;
        case DT_LONG_INT:  oss << result.Value.v_int64 << " (long)"; break;
        case DT_BOOL:      oss << (result.Value.v_bool ? "true" : "false") << " (bool)"; break;
        default:             oss << "unknown"; break;
        }
    }
    else oss << "неинициализирована";

    printDebugInfo(oss.str(), line, col);
}

void Tree::printComparisonOp(const std::string& op, const SemNode& left, const SemNode& right, const SemNode& result, int line, int col) {
    if (!debug || !interpretationEnabled) return;

    std::ostringstream oss;
    oss << "Операция сравнения: ";
    oss << "[левая: ";
    if (left.hasValue) oss << left.Value.v_int32; // для простоты, можно добавить все типы
    else oss << "неинициализирована";
    oss << "] " << op << " [правая: ";
    if (right.hasValue) oss << right.Value.v_int32;
    else oss << "неинициализирована";
    oss << "] => результат: " << (result.Value.v_bool ? "true" : "false");
    printDebugInfo(oss.str(), line, col);
}

// ----------------- Вспомогательная функция -----------------
// Преобразует enum DATA_TYPE в читаемую строку
std::string Tree::dataTypeToString(DATA_TYPE dt) {
    // В зависимости от ваших DT:
    switch (dt) {
    case DT_INT:          return "int";
    case DT_SHORT_INT:    return "short";
    case DT_LONG_INT:     return "long";
    case DT_LONGLONG_INT: return "long long";
    case DT_SCOPE:        return "SCOPE (Function/Class)"; // Используется для функций/классов
    case DT_VOID:         return "void";
    default:              return "UNKNOWN";
    }
}

// ----------------- Рекурсивная печать узла -----------------
void Tree::printNode(Tree* node, int depth) {
    if (!node) return;

    // Вычисляем отступ
    std::string indent(depth * 4, ' ');

    // 1. Печать информации о текущей области (узле)
    std::cout << indent << "--- SCOPE NODE: ";
    if (node->n) {
        std::cout << "**" << node->n->Lexem << "** ["
            << dataTypeToString(node->n->DataType)
            << "]"
            << " (Line: " << node->n->line << ", Col: " << node->n->col << ")" << std::endl;
    }
    else {
        std::cout << "**GLOBAL**" << std::endl;
    }

    // 2. Сбор и сортировка элементов для правильного порядка

    // Объявляем временный контейнер для сортируемых элементов
    std::vector<PrintItem> items_to_print;

    // 2a. Сбор всех объявлений из sym_tab (переменные, функции, классы)
    for (const auto& pair : node->sym_tab) {
        SemNode* item = pair.second;

        // Если это функция или класс, она уже будет напечатана как дочерний SCOPE NODE
        // Мы хотим печатать только переменные (не-SCOPE типы)
        if (item->DataType != DT_FUNCT && item->DataType != DT_SCOPE) {
            items_to_print.push_back({ item->line, item->col, false, (void*)item });
        }
        // Если это объявление функции/класса в глобальной области, которое не является 
        // дочерним узлом (функция/класс в GLOBAL), его нужно печатать.
        // Но для вложенных блоков (как в тесте) мы полагаемся на child.
        // Здесь оставляем только переменные для упрощения.
    }

    // 2b. Сбор всех дочерних областей (вложенные блоки, тела функций)
    for (Tree* child : node->child) {
        if (child->n) { // Проверяем, что дочерний узел имеет SemNode
            items_to_print.push_back({ child->n->line, child->n->col, true, (void*)child });
        }
    }

    // 3. Сортировка по координатам (сначала по строке, затем по столбцу)
    std::sort(items_to_print.begin(), items_to_print.end(),
        [](const PrintItem& a, const PrintItem& b) {
            if (a.line != b.line) return a.line < b.line;
            return a.col < b.col;
        });

    // 4. Вывод отсортированных элементов
    std::cout << indent << "    Declarations/Structure:" << std::endl;

    if (items_to_print.empty()) {
        std::cout << indent << "        (Empty)" << std::endl;
    }

    for (const auto& item : items_to_print) {
        if (!item.isScope) {
            // Вывод объявления переменной
            SemNode* semNode = (SemNode*)item.ptr;
            std::cout << indent << "    -> "
                << std::left << std::setw(15) << semNode->Lexem
                << std::left << std::setw(15) << "(" + dataTypeToString(semNode->DataType) + ")"
                << "(L:" << semNode->line << ", C:" << semNode->col << ")"
                << std::endl;
        }
        else {
            // Рекурсивный обход дочерней области (блока)
            Tree* childNode = (Tree*)item.ptr;
            printNode(childNode, depth + 1);
        }
    }
}

// ----------------- Точка входа -----------------
void Tree::printTree(Tree* startNode) {
    if (!startNode) {
        std::cout << "Семантическое дерево пусто (Tree::Root == nullptr)." << std::endl;
        return;
    }
    std::cout << "==========================================================" << std::endl;
    std::cout << "            СЕМАНТИЧЕСКОЕ ДЕРЕВО ОБЛАСТЕЙ ВИДИМОСТИ" << std::endl;
    std::cout << "==========================================================" << std::endl;

    printNode(startNode, 0);

    std::cout << "==========================================================" << std::endl;
}

bool Tree::isScalarType(DATA_TYPE dt) {
    // Скалярные типы в C-подобных языках включают все числовые типы и логический тип.

    return dt == DT_SHORT_INT ||
        dt == DT_INT ||
        dt == DT_LONG_INT ||
        dt == DT_LONGLONG_INT ||
        dt == DT_BOOL;
}

Tree* Tree::semIncludeClass(const std::string& className, int line, int col) {
    // 1. Создаем SemNode для самого класса
    SemNode* classInfo = new SemNode();
    classInfo->Lexem = className;
    classInfo->DataType = DT_SCOPE; // Класс - это новая область видимости
    classInfo->line = line;
    classInfo->col = col;

    // 2. Добавляем объявление класса в sym_tab ТЕКУЩЕЙ (глобальной) области
    Cur->sym_tab[className] = classInfo;

    // 3. Создаем новый Tree* узел для тела класса
    Tree* classScopeNode = new Tree(classInfo, Cur);

    // 4. Добавляем его в список дочерних узлов родителя
    Cur->child.push_back(classScopeNode);

    // 5. Входим в область класса, чтобы добавить его поля и методы
    Tree* oldCur = Cur;
    Cur = classScopeNode;

    // ... здесь парсер обрабатывает поля (c1::t, c2::c_1) ...

    // 6. Выходим из области класса
    Cur = oldCur;

    return classScopeNode;
}

Tree* Tree::semGetClass(const std::string& a, int line, int col) {
    // Ищем родительскую область (ParentScope), в которой объявлен класс 'a'.
    // Начинаем поиск с текущей области Cur, но для классов, объявленных только 
    // в Root, это должно работать, если findNodeUp корректно реализован.
    std::cout << "DEBUG: semGetClass вызван для типа: '" << a << "'" << std::endl;

    Tree* parentScopeNode = findNodeUp(Root, a); // Начинаем поиск с корня (Global)

    if (!parentScopeNode) {

        // Здесь должно выводиться правильное имя типа 'a', а не 'c'.
        semError("невозможно найти объявление класса", a, line, col);
        return nullptr;
    }

    // 1. Проверка типа в sym_tab родителя
    SemNode* classNodeInfo = parentScopeNode->sym_tab.at(a);

    if (classNodeInfo->DataType != DT_SCOPE) {
        semError("идентификатор не является классом или структурой", a, line, col);
        return nullptr;
    }

    // 2. Ищем дочерний узел Tree*, который представляет саму область класса.
    for (Tree* childNode : parentScopeNode->child) {
        // Проверяем, что SemNode* в дочернем Tree* узле соответствует искомому классу
        if (childNode->n && childNode->n->Lexem == a && childNode->n->DataType == DT_SCOPE) {
            return childNode; // Возвращаем узел области видимости класса
        }
    }

    // Если объявление в sym_tab есть, но дочерний узел области отсутствует:
    semError("внутренняя ошибка: найдено объявление класса, но отсутствует его область", a, line, col);
    return nullptr;
}

// ---- Члены класса (Поля) ----
// Ищет поле 'fieldId' в узле области видимости 'classScopeNode'
SemNode* Tree::semGetField(Tree* classScopeNode, const std::string& fieldId, int line, int col) {
    if (!classScopeNode || !classScopeNode->n || classScopeNode->n->DataType != DT_SCOPE) {
        semError("попытка получить поле из не-класса/не-области", fieldId, line, col);
        return nullptr;
    }

    // 1. Ищем поле в таблице символов класса
    auto it = classScopeNode->sym_tab.find(fieldId);

    if (it == classScopeNode->sym_tab.end()) {
        semError("член '" + fieldId + "' не найден в классе '" + classScopeNode->n->Lexem + "'", fieldId, line, col);
        return nullptr;
    }

    SemNode* fieldInfo = it->second;

    // 2. Проверяем, что это не функция (если вы разрешаете вызовы методов)
    if (fieldInfo->DataType == DT_FUNCT) {
        semError("член '" + fieldId + "' является функцией, а не переменной", fieldId, line, col);
        return nullptr;
    }

    return fieldInfo;
}

Tree* Tree::semControlLValueChain(const std::vector<std::string>& chainIds, int line, int col) {
    if (chainIds.empty()) return nullptr;

    // 1. Проверяем первый идентификатор (переменную 'c')
    Tree* scopeNode = findVarUp(Cur, chainIds[0]);

    if (!scopeNode) {
        semError("отсутствует описание переменной", chainIds[0], line, col);
        return nullptr;
    }

    // Получаем информацию о переменной 'c'
    SemNode* currentVarInfo = scopeNode->sym_tab.at(chainIds[0]);

    // Проверяем, что 'c' - это экземпляр класса
    if (currentVarInfo->DataType != DT_CLASS_INSTANCE) {
        semError("переменная '" + chainIds[0] + "' не является классом/структурой", chainIds[0], line, col);
        return nullptr;
    }

    // Для целей примера, предположим, что имя класса совпадает с лексемой (Lexem).
    // Это будет работать только если вы корректно обрабатываете DT_CLASS_INSTANCE в VarDecl.
    // В вашем отчете 'c' имеет тип UNKNOWN (L:11, C:8), что показывает на проблему в VarDecl.
    // Поскольку `c2 c;` должно быть VarDecl, убедитесь, что в VarDecl:
    // 1) Вы вызываете semGetClass('c2', ...)
    // 2) Вы устанавливаете тип c в DT_CLASS_INSTANCE, а имя класса где-то сохраняете.

    // Временное решение: предполагаем, что Lexem содержит имя класса (например, "c2")
    std::string currentClassName = currentVarInfo->Lexem; // Это должно быть "c2"

    // 2. Итерируемся по остальной цепочке (c_1, t)
    for (size_t i = 1; i < chainIds.size(); ++i) {
        std::string fieldId = chainIds[i];

        // Получаем узел области видимости класса (например, c2 или c1)
        Tree* classScopeNode = semGetClass(currentClassName, line, col);
        if (!classScopeNode) {
            semError("невозможно найти объявление класса " + currentClassName, "", line, col);
            return nullptr;
        }

        // Ищем поле в этом классе
        SemNode* fieldInfo = semGetField(classScopeNode, fieldId, line, col);
        if (!fieldInfo) {
            // Ошибка уже выведена в semGetField
            return nullptr;
        }

        // Обновляем текущий тип для следующей итерации
        if (fieldInfo->DataType == DT_CLASS_INSTANCE) {
            currentClassName = fieldInfo->Lexem; // Имя следующего класса (например, "c1")
        }
        else if (i < chainIds.size() - 1) {
            // Мы достигли не-классового типа до конца цепочки
            semError("недопустимый доступ к полю не-классового типа", fieldId, line, col);
            return nullptr;
        }

        currentVarInfo = fieldInfo;
    }

    // Возвращаем узел области видимости, в котором объявлен последний элемент цепочки.
    // (Поскольку нам нужно знать тип для присваивания, возвращаем SemNode* или его тип)
    return scopeNode; // В простейшей реализации возвращаем узел области первого идентификатора.
}









