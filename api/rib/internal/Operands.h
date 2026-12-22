/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <api/rib/Accepted.h>
#include <api/rib/Declaration.h>
#include <api/rib/Declarations.h>
#include <api/rib/Lexer.h>
#include <api/rib/Parameters.h>
#include <api/rib/Token.h>
#include <api/rib/requests/Basis.h>
#include <api/rib/requests/Declare.h>
#include <api/type/Failure.h>

#include <optional>
#include <set>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>

namespace v3d::rib::internal {

/**
 * Reads the arguments of a RIB request from a lexer: numbers, strings, arrays, handles, and the
 * parameter list that closes a request. It holds what the stream has declared, and resolves each
 * parameter's name through it.
 *
 * Each read returns false when the stream does not give what it asks for. The first such failure
 * is kept, with the line and column of the token that caused it. A handler's refusal of a request
 * is kept the same way, at the line and column of the request's name.
 **/
class Operands final {
 public:
    /** How many elements a primitive's parameters hold, by their storage class. **/
    struct Elements {
        /** One for each vertex, or 0 when the count is not known until the list has been read. **/
        unsigned int vertices { 0 };
        /** One for each face of a mesh or curve of a curves primitive, and 1 for any other. **/
        unsigned int uniforms { 1 };

        /** How many elements a parameter of a declaration holds, or 0 when it is not known. **/
        unsigned int of(const Declaration & declaration) const;
    };

    explicit Operands(const boost::shared_ptr<v3d::log::Logger> & logger);

    /** Forget what an earlier stream declared and reported, and what stopped it. **/
    void reset();

    /** The name of the request whose arguments are read next, where a refusal of it is placed. **/
    void begin(const Token & request);

    /**
     * Whether a handler took the request begin() named. A refusal is kept as the failure, unless
     * an earlier failure is kept. Its place, when it has one, becomes part of its reason, since
     * the failure's place is the request's.
     **/
    bool taken(const Accepted & accepted);

    /**
     * Ri Declare.
     *
     * @return false when the declaration text does not parse, leaving the table alone
     **/
    bool declare(const requests::Declare & request);

    /** What stopped the parse, or nothing. **/
    const std::optional<v3d::type::Failure> & failure() const;

    /**
     * Keep a message and the token's position as the failure, unless an earlier failure is kept.
     *
     * @return false
     **/
    bool fail(const std::string & message, const Token & token);

    /** Keep a message that has no token as the failure, unless an earlier failure is kept. **/
    void stop(const std::string & message);

    /** Keep a failure in place of any kept, as the cause of the failures that followed it. **/
    void cause(const v3d::type::Failure & failure);

    bool number(Lexer * lexer, float * value);
    bool text(Lexer * lexer, std::string * value);
    /** A run of numbers, bare or in one bracketed array. **/
    bool numbers(Lexer * lexer, unsigned int count, std::vector<float> * out);
    bool matrix(Lexer * lexer, glm::mat4x4 * out);
    /** A bracketed array of counts. **/
    bool counts(Lexer * lexer, std::vector<unsigned int> * out);
    /** A bracketed array of numbers of any length. **/
    bool floatArray(Lexer * lexer, std::vector<float> * out);
    /** A bracketed array of quoted strings of any length. **/
    bool strings(Lexer * lexer, std::vector<std::string> * out);

    /**
     * A light's or an object's handle, which RIB 3.03 writes as a number and later RIB writes as
     * a string.
     **/
    bool handle(Lexer * lexer, std::string * value);

    /** One direction of a Basis request: a name or sixteen numbers, then a step from 1 to 4. **/
    bool basis(Lexer * lexer, requests::Basis::Matrix * matrix, unsigned int * step);

    /**
     * The token-value pairs that close a request. A parameter that was not declared is skipped
     * when an array bounds it, and reported once.
     *
     * @param elements how many elements the primitive's parameters hold. An unbracketed
     *        parameter whose count is not known ends the parse.
     **/
    bool parameters(Lexer * lexer, const Elements & elements, ParameterList * list);

 private:
    typedef Token::Kind Kind;

    /** One parameter's values: a bracketed array, or the bare values its declaration counts. **/
    bool values(Lexer * lexer, const Declaration & declaration, const Elements & elements,
        const std::string & name, std::vector<float> * floats, std::vector<std::string> * strings);

    static void skipArray(Lexer * lexer);

    boost::shared_ptr<v3d::log::Logger> logger_;
    Declarations declarations_;
    std::optional<v3d::type::Failure> failure_;
    /** The request whose arguments are being read. **/
    Token request_;
    /** The parameters already reported, so each is reported once. **/
    std::set<std::string> reported_;
};

};  // namespace v3d::rib::internal
