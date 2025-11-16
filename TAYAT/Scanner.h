#pragma once
#include <string>
#include <utility>
using namespace std;

class Scanner {
public:
    Scanner();

    bool loadFile(const string& fileName);
    int getNextLex(string& outLex);
    std::pair<int, int> getLineCol() const;
    bool parseAssignment();

private:
    string text;
    size_t currentPos;

    char peek(size_t offset = 0) const;
    char getChar();
    void ungetChar();

    static bool isLetter(char c);
    static bool isDigit(char c);
    static bool isHexDigit(char c);
    static bool isIdentStart(char c);
    static bool isIdentPart(char c);

    void skipIgnored();
    int checkKeyword(const string& s);
};
