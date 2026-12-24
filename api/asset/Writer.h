/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <expected>
#include <string>

#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>

namespace v3d::asset {

/**
 * Writing documents to disk, the counterpart of readFile and the Json loader for reading.
 *
 * The caller decides what its document holds. These functions decide only how it is written.
 **/

/**
 * Render a document as text a person can read and diff. A scalar, an array of scalars and an
 * object of those stay on one line. Everything else is indented two spaces a level. A double
 * that a float holds exactly prints as that float, in the float's shortest form. Any other
 * double prints as a double, in its own shortest form.
 *
 * JSON has no form for infinity or NaN, and this prints them as std::to_chars spells them.
 * writeDocument() refuses a document holding one.
 *
 * It is not named serialize(), because an unqualified serialize() on a boost::json::value
 * resolves to the one-line boost::json::serialize through ADL.
 *
 * @return the document, with no trailing newline
 **/
std::string serializeDocument(const boost::json::value& document);

/**
 * Rename a finished file over another, which need not exist, in one step. A reader sees the old
 * file or the new one.
 *
 * On Windows a file that another program holds open, such as a virus scanner, cannot be replaced.
 * The rename is tried again until that program closes the file, for at most two seconds. The
 * calling thread waits for that time.
 *
 * @param from the finished file, closed, on the same volume as to
 * @param to the file it replaces
 * @return nothing, or why from cannot replace to, with the platform's reason. On a failure both
 *         files are as they were, and the caller decides what becomes of from
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> replaceFile(const boost::filesystem::path& from, const boost::filesystem::path& to);

/**
 * Replace the file at path with bytes, whole or not at all.
 *
 * The bytes go to a temporary file beside the target, which replaceFile() then renames onto the
 * target. The existing file therefore survives every failure. Nothing is flushed to the device, so
 * this is atomic against a crash but not against power loss.
 *
 * @param path the file to replace, which need not exist
 * @param bytes what it should hold
 * @return nothing, or why path does not hold bytes: the temporary cannot be opened or written,
 *         or cannot replace path, with the platform's reason. On a failure path is untouched
 *         and no temporary is left
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> writeFile(const boost::filesystem::path& path, const std::string& bytes);

/**
 * Write a document through serializeDocument() and writeFile(), terminated with a newline.
 *
 * @return the failure for a document holding an infinite or NaN number, which leaves path
 *         untouched, and otherwise what writeFile() returns
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> writeDocument(const boost::filesystem::path& path, const boost::json::value& document);

};  // namespace v3d::asset
