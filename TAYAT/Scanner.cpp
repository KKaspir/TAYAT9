#include "Scanner.h"
#include "Defines.h"
#include <fstream>
#include <sstream>
#include <iostream>

#define MAX_CONST_LEN 20 // Максимальная длина числовой константы

Scanner::Scanner() : text(), currentPos(0) {}

bool Scanner::loadFile(const string& fileName) {
    std::ifstream in(fileName);
    if (!in) return false;

    std::ostringstream ss;
    ss << in.rdbuf();
    text = ss.str();
    text.push_back('\0');
    currentPos = 0;
    return true;
}

// ---------- Вспомогательные функции ----------
char Scanner::peek(size_t offset) const {
    size_t pos = currentPos + offset;
    return (pos < text.size()) ? text[pos] : '\0';
}

char Scanner::getChar() {
    return (currentPos < text.size()) ? text[currentPos++] : '\0';
}

void Scanner::ungetChar() {
    if (currentPos > 0) --currentPos;
}

bool Scanner::isLetter(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}
bool Scanner::isDigit(char c) {
    return (c >= '0' && c <= '9');
}
bool Scanner::isHexDigit(char c) {
    return isDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}
bool Scanner::isIdentStart(char c) {
    return isLetter(c) || c == '_';
}
bool Scanner::isIdentPart(char c) {
    return isLetter(c) || isDigit(c) || c == '_';
}

// ---------- Ключевые слова ----------
int Scanner::checkKeyword(const string& s) {
    if (s == "class") return TYPE_CLASS;
    if (s == "short") return TYPE_SHORT;
    if (s == "long") return TYPE_LONG;
    if (s == "longlong") return TYPE_LONGLONG;
    if (s == "int") return TYPE_INT;
    if (s == "void") return TYPE_VOID;
    if (s == "Main") return TYPE_MAIN;
    if (s == "if") return TYPE_IF;
    if (s == "else") return TYPE_ELSE;
    if (s == "return") return TYPE_RETURN;
    return TYPE_ID;
}

// ---------- Пропуск пробелов и комментариев ----------
void Scanner::skipIgnored() {
    for (;;) {
        char c = peek();
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            getChar(); continue;
        }
        if (c == '/' && peek(1) == '/') {
            while (peek() != '\n' && peek() != '\0') getChar();
            continue;
        }
        if (c == '/' && peek(1) == '*') {
            getChar(); getChar();
            while (peek() != '\0') {
                char ch = getChar();
                if (ch == '*' && peek() == '/') { getChar(); break; }
            }
            continue;
        }
        break;
    }
}

// ---------- Основной метод: получение лексемы ----------
int Scanner::getNextLex(string& outLex) {
    outLex.clear();
    skipIgnored();

    char c = peek();
    if (c == '\0') return TYPE_END;

    int token = TYPE_ERROR; // по умолчанию

    // --- Идентификаторы / ключевые слова ---
    if (isIdentStart(c)) {
        string lex;
        lex.push_back(getChar());
        while (isIdentPart(peek())) lex.push_back(getChar());
        outLex = lex;
        token = checkKeyword(lex);
    }

    // --- Числовые константы ---
    else if (isDigit(c)) {
        string lex;
        char first = getChar();
        lex.push_back(first);
        if (first == '0' && (peek() == 'x' || peek() == 'X')) {
            lex.push_back(getChar());
            while (isHexDigit(peek())) lex.push_back(getChar());
            outLex = lex;
            token = CONST_HEX;
        }
        else {
            while (isDigit(peek())) lex.push_back(getChar());
            outLex = lex;
            token = CONST_DEC;
        }
    }

    // --- Операторы и разделители ---
    else {
        switch (c) {
        case '+':
            getChar();
            if (peek() == '+') { getChar(); outLex = "++"; token = TYPE_PLUSPLUS; break; }
            if (peek() == '=') { getChar(); outLex = "+="; token = TYPE_PLUSEQ; break; }
            outLex = "+"; token = TYPE_PLUS; break;

        case '-':
            getChar();
            if (peek() == '-') { getChar(); outLex = "--"; token = TYPE_MINUSMINUS; break; }
            if (peek() == '=') { getChar(); outLex = "-="; token = TYPE_MINUSEQ; break; }
            outLex = "-"; token = TYPE_MINUS; break;

        case '*':
            getChar();
            if (peek() == '=') { getChar(); outLex = "*="; token = TYPE_MULEQ; break; }
            outLex = "*"; token = TYPE_MUL; break;

        case '/':
            getChar();
            if (peek() == '=') { getChar(); outLex = "/="; token = TYPE_DIVEQ; break; }
            outLex = "/"; token = TYPE_DIV; break;

        case '%':
            getChar();
            if (peek() == '=') { getChar(); outLex = "%="; token = TYPE_MODEQ; break; }
            outLex = "%"; token = TYPE_MOD; break;

        case '=':
            getChar();
            if (peek() == '=') { getChar(); outLex = "=="; token = TYPE_EQ; break; }
            outLex = "="; token = TYPE_EVAL; break;

        case '!':
            getChar();
            if (peek() == '=') { getChar(); outLex = "!="; token = TYPE_UNEQ; break; }
            outLex = "!"; token = TYPE_ERROR; break;

        case '<':
            getChar();
            if (peek() == '<') {
                getChar();
                if (peek() == '=') { getChar(); outLex = "<<="; token = TYPE_SHIFTLEFTEQ; break; }
                outLex = "<<"; token = TYPE_SHIFTLEFT; break;
            }
            if (peek() == '=') { getChar(); outLex = "<="; token = TYPE_LESSOREQ; break; }
            outLex = "<"; token = TYPE_LESS; break;

        case '>':
            getChar();
            if (peek() == '>') {
                getChar();
                if (peek() == '=') { getChar(); outLex = ">>="; token = TYPE_SHIFTRIGHTEQ; break; }
                outLex = ">>"; token = TYPE_SHIFTRIGHT; break;
            }
            if (peek() == '=') { getChar(); outLex = ">="; token = TYPE_MOREOREQ; break; }
            outLex = ">"; token = TYPE_MORE; break;

        case '&':
            getChar();
            if (peek() == '=') { getChar(); outLex = "&="; token = TYPE_BITANDEQ; break; }
            outLex = "&"; token = TYPE_BITAND; break;

        case '|':
            getChar();
            if (peek() == '=') { getChar(); outLex = "|="; token = TYPE_BITOREQ; break; }
            outLex = "|"; token = TYPE_BITOR; break;

        case '^':
            getChar();
            if (peek() == '=') { getChar(); outLex = "^="; token = TYPE_BITXOREQ; break; }
            outLex = "^"; token = TYPE_BITXOR; break;

        case '~': getChar(); outLex = "~"; token = TYPE_BITNOT; break;
        case ';': getChar(); outLex = ";"; token = TYPE_SEMICOLON; break;
        case ',': getChar(); outLex = ","; token = TYPE_COMMA; break;
        case '.': getChar(); outLex = "."; token = TYPE_POINT; break;
        case '(': getChar(); outLex = "("; token = TYPE_LEFT_BRACKET; break;
        case ')': getChar(); outLex = ")"; token = TYPE_RIGHT_BRACKET; break;
        case '{': getChar(); outLex = "{"; token = TYPE_LEFT_BRACE; break;
        case '}': getChar(); outLex = "}"; token = TYPE_RIGHT_BRACE; break;
        case '[': getChar(); outLex = "["; token = TYPE_LEFT_SQBRACKET; break;
        case ']': getChar(); outLex = "]"; token = TYPE_RIGHT_SQBRACKET; break;
        case ':': getChar(); outLex = ":"; token = TYPE_COLON; break;

        default:
            outLex = string(1, getChar());
            token = TYPE_ERROR; break;
        }
    }

    // --- Вывод информации в консоль ---
    // if (token != TYPE_END) {
    //     std::cout << "Код: " << token << ", Лексема: '" << outLex << "'" << std::endl;
    // }

    return token;
}

// ---------- Подсчёт строки и столбца ----------
pair<int, int> Scanner::getLineCol() const {
    int line = 1, col = 0;
    for (size_t i = 0; i < currentPos && i < text.size(); ++i) {
        if (text[i] == '\n') { ++line; col = 0; }
        else ++col;
    }
    return { line, col };
}
