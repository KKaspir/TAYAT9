#pragma once

#include "Scanner.h"
#include "Tree.h"
#include "Defines.h"
#include "DataType.h"
#include "SemNode.h"

#include <string>
#include <vector>

using std::string;

class Diagram {
private:
    Scanner* sc;
    Tree* GlobalScope;
    DATA_TYPE LastExprType;

    // Буфер для возврата токенов
    std::vector<int> pushTok;
    std::vector<string> pushLex;

    // Текущая лексема
    int curTok;


    // Управление потоком лексем

    void pushBack(int tok, const string& lex); // Вернуть токен обратно



    // Синтаксические процедуры
    void Program();       // Главная программа
    void TopDecl();       // Класс или функция
    void ClassDecl();     // class IDENT { ... }
    void ClassBody();
    void Function();      // void IDENT ( ) Block
    void VarDecl();       // Объявление переменных
    void IdInitList(DATA_TYPE dtype);
    void IdInit(DATA_TYPE dtype);
    void Block();
    void BlockItems();
    void ExprList();
    void CallExpr();
    void LValue();

    void Stmt();          // Оператор
    void Assign(const std::vector<std::string>& lvalueChain);
    void IfStmt();        // if (Expr) Block [else Block]
    void Expr();          // Общее выражение
    void Rel();           // Отношения
    void Shift();         // Сдвиги
    void Add();           // +, -
    void Mul();           // *, /, %
    void Bit();           // Побитовые &, |, ^
    void Unary();         // Унарные +, -, ~
    void Prim();          // Первичные выражения
    void Const();         // Константы
       
public:
    string curLex;
    explicit Diagram(Scanner* scanner);
    void error(const string& msg);        // Ошибка с позицией
    void ParseProgram();  // Точка входа
    int nextToken();                      // Читать следующую лексему
    int peekToken();                      // Посмотреть лексему, не извлекая
    void ParamList(std::vector<DATA_TYPE>& paramTypes);
    void ParamDecl(std::vector<DATA_TYPE>& paramTypes);
    int ArgList();
    void Call(const string& funcName);
};
