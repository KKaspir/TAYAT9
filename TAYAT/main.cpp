#define NOMINMAX
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <iostream>
#include <fstream>
#include <string>

#include "Diagram.h"
#include "Scanner.h"

int main(int argc, char** argv) {
    SetConsoleCP(1251);
    SetConsoleOutputCP(1251);
    string fname = "input.txt";

    if (argc > 1) fname = argv[1];

    Scanner sc;
    if (!sc.loadFile(fname)) {
        cerr << "Не удалось открыть " << fname << endl;
        return 2;
    }

    Diagram dg(&sc);
    dg.ParseProgram();
    std::cout << "Завершение программы. Нажмите Enter...";
    std::cin.get();  // ждёт Enter

    return 0;
}
