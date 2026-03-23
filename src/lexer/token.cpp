#include "token.hpp"

namespace falc {

std::string_view tokenKindName(TokenKind k) {
    switch (k) {
        case TokenKind::IntLit:             return "IntLit";
        case TokenKind::FloatLit:           return "FloatLit";
        case TokenKind::StringLit:          return "StringLit";
        case TokenKind::MultilineStringLit: return "MultilineStringLit";
        case TokenKind::CharLit:            return "CharLit";
        case TokenKind::BoolLit:            return "BoolLit";
        case TokenKind::NullLit:            return "NullLit";
        case TokenKind::Ident:              return "Ident";
        case TokenKind::KwSet:              return "set";
        case TokenKind::KwStatic:           return "static";
        case TokenKind::KwFun:              return "fun";
        case TokenKind::KwPure:             return "pure";
        case TokenKind::KwAsync:            return "async";
        case TokenKind::KwReturn:           return "return";
        case TokenKind::KwRecur:            return "recur";
        case TokenKind::KwSpace:            return "space";
        case TokenKind::KwIf:               return "if";
        case TokenKind::KwElif:             return "elif";
        case TokenKind::KwElse:             return "else";
        case TokenKind::KwWhile:            return "while";
        case TokenKind::KwFor:              return "for";
        case TokenKind::KwLoop:             return "loop";
        case TokenKind::KwBreak:            return "break";
        case TokenKind::KwContinue:         return "continue";
        case TokenKind::KwSwitch:           return "switch";
        case TokenKind::KwClass:            return "class";
        case TokenKind::KwFrom:             return "from";
        case TokenKind::KwInterface:        return "interface";
        case TokenKind::KwEnum:             return "enum";
        case TokenKind::KwExportable:       return "exportable";
        case TokenKind::KwImport:           return "import";
        case TokenKind::KwUse:              return "use";
        case TokenKind::KwAlias:            return "alias";
        case TokenKind::KwIn:               return "in";
        case TokenKind::KwIs:               return "is";
        case TokenKind::KwSus:              return "sus";
        case TokenKind::KwCatch:            return "catch";
        case TokenKind::KwPanic:            return "panic";
        case TokenKind::KwAwait:            return "await";
        case TokenKind::KwSpawn:            return "spawn";
        case TokenKind::KwAll:              return "all";
        case TokenKind::KwAny:              return "any";
        case TokenKind::KwTimeout:          return "timeout";
        case TokenKind::KwThis:             return "this";
        case TokenKind::KwSuper:            return "super";
        case TokenKind::KwPy:               return "py";
        case TokenKind::KwMetainfo:         return "metainfo";
        case TokenKind::Plus:               return "+";
        case TokenKind::Minus:              return "-";
        case TokenKind::Star:               return "*";
        case TokenKind::Slash:              return "/";
        case TokenKind::Percent:            return "%";
        case TokenKind::StarStar:           return "**";
        case TokenKind::Eq:                 return "=";
        case TokenKind::EqEq:              return "==";
        case TokenKind::BangEq:            return "!=";
        case TokenKind::Gt:                return ">";
        case TokenKind::Lt:                return "<";
        case TokenKind::GtEq:              return ">=";
        case TokenKind::LtEq:              return "<=";
        case TokenKind::AmpAmp:            return "&&";
        case TokenKind::PipePipe:          return "||";
        case TokenKind::Bang:              return "!";
        case TokenKind::Question:          return "?";
        case TokenKind::Colon:             return ":";
        case TokenKind::Arrow:             return "->";
        case TokenKind::DotDot:            return "..";
        case TokenKind::DotDotEq:          return "..=";
        case TokenKind::Dot:               return ".";
        case TokenKind::Comma:             return ",";
        case TokenKind::Semicolon:         return ";";
        case TokenKind::Underscore:        return "_";
        case TokenKind::PlusEq:            return "+=";
        case TokenKind::MinusEq:           return "-=";
        case TokenKind::StarEq:            return "*=";
        case TokenKind::SlashEq:           return "/=";
        case TokenKind::StarStarEq:        return "**=";
        case TokenKind::LBrace:            return "{";
        case TokenKind::RBrace:            return "}";
        case TokenKind::LParen:            return "(";
        case TokenKind::RParen:            return ")";
        case TokenKind::LBracket:          return "[";
        case TokenKind::RBracket:          return "]";
        case TokenKind::Ellipsis:          return "...";
        case TokenKind::Dollar:            return "$";
        case TokenKind::InterpolStart:     return "${";
        case TokenKind::InterpolEnd:       return "}";
        case TokenKind::Eof:               return "EOF";
    }
    return "unknown";
}

}
