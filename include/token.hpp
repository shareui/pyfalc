#pragma once

#include <string>
#include <string_view>

namespace falc {

enum class TokenKind {
    // literals
    IntLit,
    FloatLit,
    StringLit,
    MultilineStringLit,
    CharLit,
    BoolLit,
    NullLit,

    // identifiers
    Ident,

    // keywords
    KwSet,
    KwStatic,
    KwFun,
    KwPure,
    KwAsync,
    KwReturn,
    KwRecur,
    KwSpace,
    KwIf,
    KwElif,
    KwElse,
    KwWhile,
    KwFor,
    KwLoop,
    KwBreak,
    KwContinue,
    KwSwitch,
    KwClass,
    KwFrom,
    KwInterface,
    KwEnum,
    KwExportable,
    KwImport,
    KwUse,
    KwAlias,
    KwIn,
    KwIs,
    KwSus,
    KwCatch,
    KwPanic,
    KwAwait,
    KwSpawn,
    KwAll,
    KwAny,
    KwTimeout,
    KwThis,
    KwSuper,
    KwPy,
    KwMetainfo,

    // operators
    Plus,
    Minus,
    Star,
    Slash,
    Percent,
    StarStar,
    Eq,
    EqEq,
    BangEq,
    Gt,
    Lt,
    GtEq,
    LtEq,
    AmpAmp,
    PipePipe,
    Bang,
    Question,
    Colon,
    Arrow,
    DotDot,
    DotDotEq,
    Dot,
    Comma,
    Semicolon,
    Underscore,

    // compound assignment
    PlusEq,
    MinusEq,
    StarEq,
    SlashEq,
    StarStarEq,

    // delimiters
    LBrace,
    RBrace,
    LParen,
    RParen,
    LBracket,
    RBracket,

    // special
    Ellipsis,   // ...
    Dollar,     // $ (inside interpolation)
    InterpolStart,  // ${
    InterpolEnd,    // } inside interpolation

    Eof,
};

struct Token {
    TokenKind kind;
    std::string value;
    int line;

    Token(TokenKind k, std::string v, int l)
        : kind(k), value(std::move(v)), line(l) {}
};

std::string_view tokenKindName(TokenKind k);

}
