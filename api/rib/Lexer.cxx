/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Lexer.h"

#include <api/rib/source/Characters.h>
#include <api/type/Failure.h>
#include <api/type/Place.h>

#include "Token.h"

#include <cstdlib>
#include <ios>
#include <iosfwd>
#include <istream>
#include <optional>
#include <string>

namespace v3d::rib {

Lexer::Lexer(std::istream & stream) : in_(stream) {
    // the stream is read from where it stands, which is not always its beginning
    std::streampos start = stream.tellg();
    if (start == std::streampos(-1)) {
        start = 0;
    }
    char header[3] = { 0, 0, 0 };
    stream.read(header, 3);
    const std::streamsize count = stream.gcount();
    stream.clear();

    const unsigned char first = static_cast<unsigned char>(header[0]);
    const unsigned char second = static_cast<unsigned char>(header[1]);
    const unsigned char third = static_cast<unsigned char>(header[2]);
    // a UTF-8 byte order mark is text, not an encoded request, and is skipped
    const bool marked = count >= 3 && first == UTF8_BOM1 && second == UTF8_BOM2 && third == UTF8_BOM3;
    stream.seekg(marked ? start + std::streamoff(3) : start);
    if (marked) {
        return;
    }
    if (count >= 2 && first == GZIP_ID1 && second == GZIP_ID2) {
        failure_ = v3d::type::Failure { .reason = "gzipped RIB is not supported - the stream opens with a gzip header", .place = {} };
    } else if (count >= 1 && first >= FIRST_ENCODED_BYTE) {
        failure_ = v3d::type::Failure { .reason = "binary RIB is not supported - the stream opens with an encoded request", .place = {} };
    }
}

void Lexer::skipSpace() {
    for (;;) {
        const int character = in_.look();
        if (source::Characters::space(character)) {
            in_.get();
        } else if (character == '#') {
            while (in_.look() != source::Characters::END && in_.look() != '\n') {
                in_.get();
            }
        } else {
            return;
        }
    }
}

Token Lexer::fail(const std::string & message, unsigned int line, unsigned int column) {
    if (!failure_) {
        failure_ = v3d::type::Failure { .reason = message, .place = v3d::type::Place { .source = {}, .line = line, .column = column } };
    }
    return Token(Token::Kind::END, {.line = line, .column = column});
}

Token Lexer::scanString(unsigned int line, unsigned int column) {
    in_.get();  // the opening quote
    std::string text;
    if (!in_.quoted(false, &text)) {
        return fail("unterminated string starting", line, column);
    }
    return Token(Token::Kind::STRING, text, {.line = line, .column = column});
}

Token Lexer::scanNumber(unsigned int line, unsigned int column) {
    std::string text;
    bool digits = false;
    if (in_.look() == '+' || in_.look() == '-') {
        text += static_cast<char>(in_.get());
    }
    while (source::Characters::digit(in_.look())) {
        text += static_cast<char>(in_.get());
        digits = true;
    }
    if (in_.look() == '.') {
        text += static_cast<char>(in_.get());
        while (source::Characters::digit(in_.look())) {
            text += static_cast<char>(in_.get());
            digits = true;
        }
    }
    if (digits && (in_.look() == 'e' || in_.look() == 'E')) {
        text += static_cast<char>(in_.get());
        if (in_.look() == '+' || in_.look() == '-') {
            text += static_cast<char>(in_.get());
        }
        while (source::Characters::digit(in_.look())) {
            text += static_cast<char>(in_.get());
        }
    }
    if (!digits) {
        return fail("'" + text + "' is not a number", line, column);
    }
    return Token(std::strtof(text.c_str(), nullptr), {.line = line, .column = column});
}

Token Lexer::scanIdentifier(unsigned int line, unsigned int column) {
    std::string text;
    while (source::Characters::alpha(in_.look()) || source::Characters::digit(in_.look())) {
        text += static_cast<char>(in_.get());
    }
    return Token(Token::Kind::IDENTIFIER, text, {.line = line, .column = column});
}

Token Lexer::scan() {
    if (failure_) {
        return Token(Token::Kind::END, {.line = in_.line(), .column = in_.column()});
    }
    skipSpace();

    const unsigned int line = in_.line();
    const unsigned int column = in_.column() + 1;
    const int character = in_.look();
    if (character == source::Characters::END) {
        return Token(Token::Kind::END, {.line = line, .column = column});
    }
    if (character == '[') {
        in_.get();
        return Token(Token::Kind::ARRAY_BEGIN, {.line = line, .column = column});
    }
    if (character == ']') {
        in_.get();
        return Token(Token::Kind::ARRAY_END, {.line = line, .column = column});
    }
    if (character == '"') {
        return scanString(line, column);
    }
    if (character == '+' || character == '-' || character == '.' || source::Characters::digit(character)) {
        return scanNumber(line, column);
    }
    if (source::Characters::alpha(character)) {
        return scanIdentifier(line, column);
    }
    in_.get();
    return fail(std::string("unexpected character '") + static_cast<char>(character) + "'", line, column);
}

Token Lexer::next() {
    if (peeking_) {
        peeking_ = false;
        return peeked_;
    }
    return scan();
}

const Token & Lexer::peek() {
    if (!peeking_) {
        peeked_ = scan();
        peeking_ = true;
    }
    return peeked_;
}

const std::optional<v3d::type::Failure> & Lexer::failure() const {
    return failure_;
}

};  // namespace v3d::rib
