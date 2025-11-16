#pragma once
#include <string>
#include <vector>
#include <cstdint>

#include "DataType.h"
#include "Tree.h"

using namespace std;

struct SemNode {
    // 1. ИСПОЛЬЗУЕМ Lexem вместо id, как требуется в printTree
    std::string Lexem;    // <-- Имя идентификатора (Lexem)
    DATA_TYPE DataType;   // тип объекта 
    bool hasValue = false; // есть ли известное константное значение

    // 2. ИСПОЛЬЗУЕМ Line и Col ВМЕСТО line и col
    int line;             // <-- Строка объявления
    int col;              // <-- Позиция в строке
    string id;
    union {
        int16_t v_int16;
        int32_t v_int32;
        int64_t v_int64;
        bool v_bool;
    } Value; // само значение

    int Param; // число формальных параметров (для функций) 
    std::vector<DATA_TYPE> ParamTypes; // список типов формальных параметров (для функций)

    Tree* ClassScopePtr = nullptr;
};