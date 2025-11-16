#pragma once
#include <string>
#include <vector>
#include <iostream>
#include <map>
#include "DataType.h"

// forward declaration
struct SemNode;

struct PrintItem {
    int line;
    int col;
    // true, если это вложенная область (Tree*), false, если объявление (SemNode*)
    bool isScope;
    void* ptr;    // Указатель на SemNode* или Tree*
};

class Tree {
public:
    SemNode* n;       // узел семантики
    Tree* Up;         // родитель
    Tree* Left;       // первый дочерний
    Tree* Right;      // сосед справа
    int NodeId;
    std::map<std::string, SemNode*> sym_tab;
    std::vector<Tree*> child;


    static Tree* Root;
    static Tree* Cur;
    static bool interpretationEnabled;
    static bool debug;
    static Tree* currentFunction;
    static Tree* semControlLValueChain(const std::vector<std::string>& chainIds, int line, int col);

    Tree(SemNode* node = nullptr, Tree* up = nullptr);
    ~Tree();

    // ---- Структура дерева ----
    void setLeft(SemNode* Data);
    void setRight(SemNode* Data);
    static void printTree(Tree* startNode);
    static void printNode(Tree* node, int depth);
    static std::string dataTypeToString(DATA_TYPE dt);
    std::string makeLabel(const Tree* tree) const;

    // ---- Семантические функции ----
    static Tree* findNodeUp(Tree* From, const std::string& id);
    static Tree* findVarUp(Tree* From, const std::string& id);
    static Tree* findUpOneLevel(Tree* From, const std::string& id);
    static Tree* findNodeInScope(Tree* classNode, const std::string& id);
    static bool dupControl(Tree* Addr, const std::string& a);
    static Tree* semInclude(const std::string& a, DATA_TYPE t, int line, int col);
    static Tree* semIncludeConstant(const std::string& a, DATA_TYPE t, const std::string& value, int line, int col);
    static Tree* semGetVar(const std::string& a, int line, int col);
    static Tree* semGetFunct(const std::string& a, int line, int col);
    static Tree* semGetClass(const std::string& a, int line, int col);
    static Tree* semIncludeClass(const std::string& className, int line, int col);
    static Tree* semEnterBlock(const std::string& a, int line, int col);
    static SemNode* semGetField(Tree* classScopeNode, const std::string& fieldId, int line, int col);
    static void semExitBlock();


    static void semSetParam(Tree* Addr, int n);
    static void semSetParamTypes(Tree* Addr, const std::vector<DATA_TYPE>& types);
    static void semControlParamTypes(Tree* Addr, const std::vector<DATA_TYPE>& argTypes, int line, int col);

    // ---- Интерпретация ----
    static void executeFunctionCall(const std::string& funcName, const std::vector<SemNode>& args, int line, int col);
    static void setVarValue(const std::string& name, const SemNode& value, int line, int col);
    static SemNode getVarValue(const std::string& name, int line, int col);

    // ---- Операции ----
    static SemNode executeArithmeticOp(const SemNode& left, const SemNode& right, const std::string& op, int line, int col);
    static SemNode executeComparisonOp(const SemNode& left, const SemNode& right, const std::string& op, int line, int col);
    static SemNode executeShiftOp(const SemNode& left, const SemNode& right, const std::string& op, int line, int col);
    static SemNode castToType(const SemNode& value, DATA_TYPE targetType, int line, int col, bool showWarning = true);
    static bool canImplicitCast(DATA_TYPE from, DATA_TYPE to);
    static DATA_TYPE getMaxType(DATA_TYPE t1, DATA_TYPE t2);

    // ---- Отладка и вывод ----
    static void printDebugInfo(const std::string& message, int line = -1, int col = -1);
    static void printAssignment(const std::string& varName, const SemNode& value, int line, int col);
    static void printFunctionCall(const std::string& funcName, const std::vector<SemNode>& args, int line, int col);
    static void printArithmeticOp(const std::string& op, const SemNode& left, const SemNode& right, const SemNode& result, int line, int col);
    static void printTypeConversionWarning(DATA_TYPE from, DATA_TYPE to, const std::string& context, const std::string& expression, int line, int col);

    // ---- Ошибки ----
    static void semError(const std::string& msg, const std::string& id = "", int line = 0, int col = 0);
    static void interpError(const std::string& msg, const std::string& id = "", int line = 0, int col = 0);

    // ---- Режимы ----
    static void enableInterpretation();
    static void disableInterpretation();
    static bool isInterpretationEnabled();
    static void enableDebug();
    static void disableDebug();
    static bool isDebugEnabled();

    void printComparisonOp(const std::string& op, const SemNode& left, const SemNode& right, const SemNode& result, int line, int col);
    void printLogicalOp(const std::string& op, const SemNode& left, const SemNode& right, const SemNode& result, int line, int col);
    void printUnaryOp(const std::string& op, const SemNode& operand, const SemNode& result, int line, int col);
    static bool isScalarType(DATA_TYPE dt);

};
