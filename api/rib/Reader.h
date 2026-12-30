/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <api/type/Failure.h>

#include <cstdint>
#include <expected>
#include <iosfwd>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "Accepted.h"
#include "Geometry.h"
#include "Handler.h"
#include "Lexer.h"
#include "Token.h"

#include <boost/shared_ptr.hpp>

/**
 * RIB: the lexer and the reader of an ASCII RIB stream, the handler a renderer implements, the
 * declarations and parameters of a request, and a writer and a recorder of requests.
 **/
namespace v3d::rib {

namespace internal {
class Operands;
};  // namespace internal

/**
 * Reads an ASCII RIB stream and calls a handler for each request.
 *
 * The handler is passed to read() and not stored, so a test can pass a handler that only
 * counts requests.
 *
 * An unrecognised request is reported once per name, and its arguments are skipped. An
 * argument is always a string, a number or an array, so the next identifier begins the next
 * request. The report matters because **a scene that rendered nothing looks, from outside,
 * the same as a scene that was not understood**.
 *
 * A `ReadArchive` is read in place: the handler says where its file is, and the file's requests
 * go to the handler before the request after it. The file shares the declarations, the open blocks
 * and the open motion block of the file that names it. An archive the handler does not find is
 * reported once, and skipped. One that reads itself is refused.
 *
 * The read stops at the first request whose arguments do not parse, or that the handler refuses,
 * and returns why, at the line and column where it stopped, in the file that holds them.
 **/
class Reader final {
 public:
    explicit Reader(const boost::shared_ptr<v3d::log::Logger> & logger);
    Reader(const Reader &) = delete;
    Reader & operator=(const Reader &) = delete;
    ~Reader();

    /**
     * @param path the file to read, which a failure's place names
     * @param handler where the requests go
     * @return what stopped the read, when it stopped before the end of the stream
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> read(const std::string & path, Handler * handler);
    /**
     * @param stream the RIB to read
     * @param handler where the requests go
     * @param source what a failure's place names the stream as, or empty
     * @return what stopped the read, when it stopped before the end of the stream
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> read(std::istream & stream, Handler * handler, const std::string & source = {});

    /**
     * The requests this reader does not implement, in the order they were first met.
     **/
    const std::vector<std::string> & unrecognised() const;

    /**
     * The requests that were read but not built, once each. A primitive that deforms inside
     * a motion block is one, and an archive the handler does not find is another.
     **/
    const std::vector<std::string> & unsupported() const;

 private:
    typedef Token::Kind Kind;

    /**
     * The result of offering a request name to one group of requests.
     *
     * Unhandled is not a failure: it means the name belongs to another group, and the next
     * group is tried. Only the last group's Unhandled is a request this reader does not recognise.
     **/
    enum class Result : std::uint8_t {
        Unhandled,
        Handled,
        Failed
    };

    /**
     * Read every request of one stream, up to its end or to what stops the read, which operands_
     * then holds.
     *
     * @param source what a failure's place names the stream as, or empty
     **/
    void requests(std::istream & stream, Handler * handler, const std::string & source);
    bool request(const std::string & name, Lexer * lexer, Handler * handler);

    /** Handled when the handler took the request, and Failed, keeping its refusal, when not. **/
    Result taken(const Accepted & accepted);

    /**
     * The request set, split the way the RI standard groups it. Each group takes a request's
     * name, and reads the request or returns Unhandled.
     **/
    /**
     * The requests that are a name and a parameter list and nothing else. They are read the
     * same way, and differ only in the handler method they call.
     **/
    Result namedRequest(const std::string & name, Lexer * lexer, Handler * handler);
    Result optionRequest(const std::string & name, Lexer * lexer, Handler * handler);
    Result cameraRequest(const std::string & name, Lexer * lexer, Handler * handler);
    Result displayRequest(const std::string & name, Lexer * lexer, Handler * handler);
    Result lensRequest(const std::string & name, Lexer * lexer, Handler * handler);
    Result sampleRequest(const std::string & name, Lexer * lexer, Handler * handler);
    Result blockRequest(const std::string & name, Lexer * lexer, Handler * handler);
    Result transformRequest(const std::string & name, Lexer * lexer, Handler * handler);
    Result motionRequest(const std::string & name, Lexer * lexer, Handler * handler);
    Result attributeRequest(const std::string & name, Lexer * lexer, Handler * handler);
    Result shaderRequest(const std::string & name, Lexer * lexer, Handler * handler);
    Result networkRequest(const std::string & name, Lexer * lexer, Handler * handler);
    Result objectRequest(const std::string & name, Lexer * lexer, Handler * handler);
    /** ReadArchive, whose file is read before this returns. **/
    Result archiveRequest(const std::string & name, Lexer * lexer, Handler * handler);
    /** The geometric primitives, which internal::Primitives reads. **/
    Result primitiveRequest(const std::string & name, Lexer * lexer, Geometry * handler);

    /** Skip an unrecognised request's arguments, up to the next request's name. **/
    static void skipArguments(Lexer * lexer);

    boost::shared_ptr<v3d::log::Logger> logger_;
    /** Reads each request's arguments, and holds what the stream declared and what stopped it. **/
    std::unique_ptr<internal::Operands> operands_;
    std::vector<std::string> unrecognised_;
    std::vector<std::string> unsupported_;
    /** The requests and filters already reported, so each is reported once. **/
    std::set<std::string> reported_;
    /** The streams being read: the one read() was given, then each archive open inside it. **/
    std::vector<std::string> sources_;
    /** Whether a motion block is open, and how many primitives it has held. **/
    bool motion_ = false;
    unsigned int motionPrimitives_ = 0;
};

};  // namespace v3d::rib
