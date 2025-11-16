#pragma once

// ------------------------------------------------------------
// Коды лексем (в соответствии с таблицей для условий ТАЯТ 4)
// ------------------------------------------------------------

// Идентификаторы
#define TYPE_ID              1    // Идентификатор

// Ключевые слова
#define TYPE_CLASS           10
#define TYPE_SHORT           11
#define TYPE_LONG            12
#define TYPE_LONGLONG        13
#define TYPE_INT             14
#define TYPE_VOID            15
#define TYPE_RETURN          16
#define TYPE_MAIN            17
#define TYPE_IF              18
#define TYPE_ELSE            19

// Константы
#define CONST_DEC            20   // Константа (10 с/с)
#define CONST_HEX            21   // Константа (16 с/с)

// Специальные знаки
#define TYPE_POINT           30   // .
#define TYPE_COMMA           31   // ,
#define TYPE_SEMICOLON       32   // ;
#define TYPE_COLON           33   // :
#define TYPE_LEFT_BRACKET    34   // (
#define TYPE_RIGHT_BRACKET   35   // )
#define TYPE_LEFT_BRACE      36   // {
#define TYPE_RIGHT_BRACE     37   // }
#define TYPE_LEFT_SQBRACKET  38   // [
#define TYPE_RIGHT_SQBRACKET 39   // ]

// Знаки операций и присваивания
#define TYPE_MODEQ           40   // %=
#define TYPE_DIVEQ           41   // /=
#define TYPE_MULEQ           42   // *=
#define TYPE_MINUSEQ         43   // -=
#define TYPE_PLUSEQ          44   // +=
#define TYPE_EVAL            45   // =

#define TYPE_BITOR           46   // |
#define TYPE_BITAND          47   // &
#define TYPE_BITXOR          48   // ^
#define TYPE_BITNOT          49   // ~

#define TYPE_UNEQ            50   // !=
#define TYPE_EQ              51   // ==
#define TYPE_LESSOREQ        52   // <=
#define TYPE_LESS            53   // <
#define TYPE_MOREOREQ        54   // >=
#define TYPE_MORE            55   // >

#define TYPE_MINUS           56   // -
#define TYPE_PLUS            57   // +
#define TYPE_MOD             58   // %
#define TYPE_DIV             59   // /
#define TYPE_MUL             60   // *

#define TYPE_SHIFTLEFT       61   // <<
#define TYPE_SHIFTRIGHT      62   // >>
#define TYPE_SHIFTLEFTEQ     63   // <<=
#define TYPE_SHIFTRIGHTEQ    64   // >>=
#define TYPE_BITOREQ         65   // |=
#define TYPE_BITANDEQ        66   // &=
#define TYPE_BITXOREQ        67   // ^=
#define TYPE_MINUSMINUS      68   // --
#define TYPE_PLUSPLUS        69   // ++

// Дополнительно
#define TYPE_END             100  // Конец исходного модуля
#define TYPE_ERROR           404  // Ошибочный символ
