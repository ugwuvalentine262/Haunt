// =============================================================================
// Haunt - tic-tac-toe self-play data generator for PhantomX
// =============================================================================
//
// WHAT THIS PROGRAM DOES
// ----------------------
// Two agents play tic-tac-toe against each other. Neither agent has a
// strategy: on every turn the agent to move picks one of the empty squares
// uniformly at random (every empty square is equally likely), and the agent
// that moves first is also chosen at random for every game.
//
// Games are played one after another until the samples file holds the
// requested number of samples. Only the WINNING agent's moves are turned into
// samples:
//   * drawn games are thrown away (nobody won, so there is nothing to learn),
//   * the loser's moves are never logged. The loser only shows up as "enemy"
//     pieces on the board, from the winner's point of view.
//
// Up to two files are written:
//   * the SAMPLES file (different on every run): the dynamic part. Always
//     written.
//   * the SCHEMA file  (identical on every run that uses the same goal_id):
//     the static part. It describes the attributes and carries the goal_id
//     from the input file. OPTIONAL: it is only written when "schema_file"
//     is given in the input file, and skipped when that field is missing or
//     null.
//
// The samples file is meant to be used with PhantomX-learner in offline mode.
//
//
// HOW TO BUILD AND RUN
// --------------------
//   g++ -std=c++17 -O2 -Wall -Wextra -o haunt haunt.cpp
//   ./haunt input.json
//
// (-std=c++17 selects the C++17 language standard, -O2 turns on optimisation,
//  -Wall -Wextra turn on helpful compiler warnings.)
//
//
// THE INPUT FILE (one flat JSON object, strings and numbers only; null is
// also accepted, but only for "schema_file")
// ---------------------------------------------------------------
//   {
//     "goal_id":       1,                required, whole number in [0, 2^64 - 1]
//     "decay_rate":    0.5,              required, number in [0, 1]
//     "certainty_threshold": 0.1,        optional, number in [0, 1), default 0
//     "num_samples":   10000,            required, whole number >= 1
//     "max_games":     100000,           optional, whole number >= 1, default: no limit
//     "samples_file":  "samples.json",   required, where the samples are written
//     "schema_file":   "schema.json"     optional, where the schema is written;
//                                        missing or null = no schema file
//   }
//
//   goal_id        MANDATORY. An unsigned 64-bit integer (uint64) that names
//                  the goal this dataset is generated for. Haunt does not
//                  interpret it: it only copies it, unchanged, into the
//                  schema file (see "THE SCHEMA FILE" below), so that the
//                  schema and the samples trained from it can be tied to one
//                  goal. The accepted range is 0 to 18446744073709551615
//                  (2^64 - 1), both included. It must be written as a plain
//                  integer: no minus sign, no decimal point, no exponent
//                  (so 7 is valid, while -7, 7.0 and 7e0 are errors) and no
//                  quotes (a string "7" is an error). The value is read
//                  exactly, digit for digit, NOT through a double, so even
//                  values above 2^53 survive without rounding.
//                  The field is required even when "schema_file" is left
//                  out: the goal is part of every run's configuration, and
//                  it is always echoed in the log.
//   decay_rate     How fast certainty fades into the past. The winner's last
//                  move has certainty 1. The winner's move before it has
//                  certainty decay_rate, the one before that decay_rate^2,
//                  and so on. (Only the winner's moves are counted, the
//                  loser's moves in between are skipped.)
//   certainty_threshold
//                  Samples whose certainty is LESS THAN OR EQUAL TO this value
//                  are discarded; only samples with a certainty strictly above
//                  it are kept. Because the threshold is never negative, a
//                  sample with a certainty of exactly 0 is ALWAYS discarded
//                  (0 is never above the threshold). Because the threshold is
//                  below 1, the winning move (certainty 1) is always kept.
//   num_samples    Exactly this many samples end up in the samples file.
//   schema_file    Where to write the schema (constant for a given goal_id,
//                  see "THE SCHEMA FILE"). If the field is left
//                  out, or its value is null, no schema file is written and
//                  the run continues normally. An empty string "" is NOT the
//                  same as null: it is reported as an error, because it is
//                  most likely a mistake. It must also be a different file
//                  from samples_file.
//   max_games      Safety cap on the total number of games played (draws
//                  count too). If it is reached before num_samples samples
//                  exist, whatever was collected is still written, an error
//                  is reported and the program exits with code 2.
//
//
// THE SAMPLES FILE
// ----------------
// A JSON array. Every element describes one move of a winning player:
//
//   [certainty, ["square_K"], [a0, a1, a2, a3, a4, a5, a6, a7, a8]]
//
//   certainty   number in (0, 1].
//   "square_K"  the square the winner played, K = 1..9 (K - 1 is the board
//               position 0..8, counted row by row from the top left).
//   a0..a8      the attribute indices that are TRUE for the board as it was
//               BEFORE the winner's move, seen from the winner's side.
//
// ATTRIBUTE ENCODING
// ------------------
// There are 27 attribute indices (0 to 26): three per square. For square s
// (0 to 8):
//     index 3*s + 0   is true if square s is EMPTY
//     index 3*s + 1   is true if square s holds an ENEMY piece
//     index 3*s + 2   is true if square s holds a FRIEND piece
// Exactly one of the three is true for every square, so every sample lists
// exactly 9 indices, in ascending order.
//
// A small example. Suppose the board before the winner's move looks like this
// (F = friend, E = enemy, . = empty) and the winner plays square 2:
//
//         F E .          square 0 is a friend -> index 3*0 + 2 = 2
//         . F E          square 1 is an enemy -> index 3*1 + 1 = 4
//         . . .          square 2 is empty    -> index 3*2 + 0 = 6
//                        square 3 is empty    -> index 3*3 + 0 = 9
//                        square 4 is a friend -> index 3*4 + 2 = 14
//                        square 5 is an enemy -> index 3*5 + 1 = 16
//                        squares 6, 7, 8 are empty -> 18, 21, 24
//
// so the sample is  [certainty, ["square_3"], [2, 4, 6, 9, 14, 16, 18, 21, 24]]
//
//
// THE SCHEMA FILE
// ---------------
// Only written when "schema_file" is given. A JSON object with FOUR
// top-level fields, in this order:
//
//   "goal_id"  the goal_id of the input file, written as a plain JSON integer
//              (an unsigned 64-bit value, so it can be larger than 2^53;
//              consumers that read JSON numbers as doubles must take care
//              to read it as a 64-bit integer). It is deliberately the FIRST
//              field, so it is the first thing a reader of the file sees.
//   "x"        75 named groups of attribute indices, each tied to ONE state
//              (empty, enemy or friend): 24 line groups such as "row_1_empty",
//              24 "not" / combined groups such as "not_row_1_friend", and 27
//              single-square groups such as "sq_5_empty" (see "THE X GROUPS"
//              below)
//   "y"        for every square label, the attribute indices of that square
//   "args"     the list of the nine square labels, in order
//
// Everything except "goal_id" is the same on every run. "goal_id" is the only
// part that depends on the input file, so two runs with the same goal_id
// write byte-identical schema files.
//
//
// THE X GROUPS
// ------------
// How the learner uses a group: it looks at one sample at a time and routes
// the sample LEFT if the sample's index list (sample.x) and the group have at
// least one index in common, and RIGHT if they have none. The indices of
// "x", of "y" and of every sample share ONE index space (0..26, see ATTRIBUTE
// ENCODING above), and the learner simply intersects them.
//
// Three kinds of group exist, 75 in total. Every kind is built the same way:
// pick a SET OF SQUARES, pick a state t, and take the index 3*s + t of every
// square s in the set. A sample is routed left iff at least one square of the
// set is in that state.
//
//   1. Line groups, 24 of them. For each of the 8 lines
//          row_1, row_2, row_3, col_1, col_2, col_3, diag_1, diag_2
//      and each of the 3 states {empty, enemy, friend} there is one group
//      called "<line>_<state>", for example "row_1_empty". Its indices are
//      3*s + t for every square s on the line, where t is 0 (empty),
//      1 (enemy) or 2 (friend). Examples:
//          row_1_empty  = [0, 3, 6]      (squares 0, 1, 2, all "empty" indices)
//          col_2_friend = [5, 14, 23]    (squares 1, 4, 7, all "friend" indices)
//          diag_2_enemy = [7, 13, 19]    (squares 2, 4, 6, all "enemy" indices)
//      A sample is routed left on "<line>_<state>" if and only if AT LEAST ONE
//      square on that line is in that state. For example "row_1_friend" asks
//      "does the player already hold a piece somewhere in the top row?".
//
//   2. "Not" and combined groups, 24 of them. They are the state-specific
//      versions of the groups the schema had before (not_row_1 ... and so on):
//          not_row_<i>       all squares of the rows other than row i
//                            (not_row_1 = rows 2 and 3 = squares 3..8)
//          not_col_<i>       all squares of the columns other than column i
//          diag_1_not_col_1  diag_1 together with not_col_1
//                            (squares 0, 4, 8 plus columns 2 and 3)
//          diag_2_not_row_1  diag_2 together with not_row_1
//                            (squares 2, 4, 6 plus rows 2 and 3)
//      That is 3 + 3 + 2 = 8 sets of squares. Each is combined with each of
//      the 3 states, giving the group names "<set>_<state>", for example
//      "not_row_1_friend" = [11, 14, 17, 20, 23, 26] and
//      "diag_1_not_col_1_empty" = [0, 3, 6, 12, 15, 21, 24]. A sample is routed
//      left iff at least one square of the set is in that state; "not" only
//      describes WHICH squares the set covers, it does not negate the state.
//
//   3. Square groups, 27 of them. For each square k = 1..9 and each state
//      there is one group "sq_<k>_<state>" with the single index
//      3*(k-1) + t. Examples: sq_5_empty = [12], sq_1_friend = [2]. A sample
//      is routed left on "sq_<k>_<state>" if and only if square k is in that
//      state.
//
// WHY WHOLE-SQUARE GROUPS WERE REMOVED
// An earlier version of the schema had groups such as "row_1" that held ALL
// THREE indices (empty, enemy, friend) of every square they covered. That
// cannot work. Every sample lists exactly one of {3s, 3s+1, 3s+2} for every
// square s, so every sample overlaps every such group. Nothing was ever routed
// right, no split could separate any samples, and the learner found no valid
// split (every score was 0). A group is only useful when some samples overlap
// it and others do not, so every group must be tied to a single state. The
// smoke test (tests/smoke.cmake) checks this property on a generated dataset.
//
//
// EXIT CODES
// ----------
//   0  success
//   1  error (bad command line, bad input file, files that cannot be written)
//   2  max_games was reached before num_samples samples were collected
//
//
// WHERE THINGS GO
// ---------------
//   std::cerr  errors and warnings that need attention
//   std::clog  information while running (settings, progress)
//   std::cout  the final summary
//
// (All three print to the terminal. Keeping them apart lets you redirect them
//  separately, for example  ./haunt input.json 2> log.txt  saves only the
//  messages of cerr and clog to a file.)
//
//
// HOW THE SOURCE IS ORGANISED
// ---------------------------
//   Part 1  tiny helpers (constants, number and label formatting)
//   Part 2  reading and validating the input file (a small JSON parser)
//   Part 3  playing random games
//   Part 4  turning a won game into samples
//   Part 5  writing the output files
//   Part 6  statistics and the main program
// =============================================================================

// ---- Standard library headers ------------------------------------------------
// Each #include pulls in a piece of the C++ standard library. They are listed
// alphabetically, with a note on what this program needs from each one.
#include <algorithm>    // std::sort, std::unique, std::reverse, std::min
#include <array>        // std::array: a fixed-size array that knows its own size
#include <chrono>       // clocks and durations, used for progress reports and timing
#include <cmath>        // std::floor, std::isfinite, std::round
#include <cstdint>      // fixed-size integers such as std::uint8_t and std::uint64_t
#include <cstdio>       // std::snprintf: formatting numbers into text
#include <cstdlib>      // std::strtod: converting text into numbers
#include <fstream>      // std::ifstream / std::ofstream: reading and writing files
#include <iostream>     // std::cout, std::cerr, std::clog
#include <initializer_list>  // std::initializer_list (the {a, b, c} argument lists)
#include <map>          // std::map: key -> value lookup table
#include <set>          // std::set: used to check that group names are unique
#include <random>       // random number generation
#include <sstream>      // std::ostringstream: building text in memory
#include <stdexcept>    // std::runtime_error, std::logic_error
#include <string>       // std::string
#include <utility>      // std::pair
#include <vector>       // std::vector: a resizable array

// Everything below lives in an "anonymous namespace". That is the C++ way of
// saying "these names are private to this file". It prevents clashes if this
// code is ever combined with other code, and lets the compiler optimise
// better. Only main() (at the very bottom) is outside of it.
namespace {

// =============================================================================
// Part 1: tiny helpers
// =============================================================================

// Number of squares on the board, and the number of attribute indices used
// per square (empty / enemy / friend).
//
// "constexpr" means the value is known while compiling, so it is a true
// constant. Using named constants instead of writing 9 and 3 everywhere makes
// the code easier to read and to change.
constexpr int kSquares = 9;
constexpr int kStatesPerSquare = 3;

// The three possible states of a square, seen from the winner's side. The
// value is the offset added to 3 * square to get the attribute index (see
// "ATTRIBUTE ENCODING" at the top of this file).
constexpr int kStateEmpty = 0;
constexpr int kStateEnemy = 1;
constexpr int kStateFriend = 2;

// Converts a number to the shortest text that still reads back as exactly the
// same double (for example 0.1 stays "0.1" instead of becoming the longer
// 0.10000000000000001). The text is always a valid JSON number because this
// function is only called with finite values.
//
// How it works: a double needs at most 17 significant digits to be written
// down exactly, and most "nice" values need far fewer. So we try 15, then 16,
// then 17 digits and stop at the first one that converts back to the very
// same number.
std::string format_number(double value) {
    char buffer[64];  // plenty of room for any double written with 17 digits
    for (int precision = 15; precision <= 17; ++precision) {
        // snprintf writes the number into "buffer". "%.*g" means: "general
        // format, with the number of significant digits given by the next
        // argument". It writes things like 0.5, 0.125, 1 or 1e-05.
        std::snprintf(buffer, sizeof buffer, "%.*g", precision, value);

        // strtod converts the text back into a double. If we got the same
        // number back, this precision is enough.
        if (std::strtod(buffer, nullptr) == value) {
            break;
        }
    }
    return std::string(buffer);
}

// The label of a board square (0..8) as it appears in the files: "square_1"
// to "square_9". Labels are 1-based on purpose; everything else in this
// program is 0-based. This is the ONLY place where that conversion happens,
// so there is no risk of an off-by-one mistake elsewhere.
std::string label_for(int square) {
    return "square_" + std::to_string(square + 1);
}

// =============================================================================
// Part 2: reading the input file
// =============================================================================
//
// The input file is a flat JSON object that only contains strings and
// numbers, so a small hand-written parser is enough (no JSON library needed).
// It is strict: anything it does not understand is reported as an error with
// the line and column where the problem is.

// One value from the input file: a string, a number, or null.
struct JsonValue {
    bool is_null = false;    // true: the value is the JSON literal null
    bool is_string = false;  // true: the value is a string (when is_null is false)
    std::string text;        // the string itself (only used when is_string is true)
    double number = 0.0;     // the number itself (only used for numbers)

    // Exact integer reading of the number. A double has only 53 bits of
    // precision, so it cannot hold every uint64 (for example 2^64 - 1 would be
    // rounded). For this reason the parser ALSO keeps an exact copy of the
    // number whenever the number is written as a plain unsigned integer, i.e.
    // digits only: no minus sign, no fraction, no exponent ("7" qualifies,
    // while "-7", "7.0" and "7e0" do not). Fields that need an exact 64-bit
    // integer (goal_id) read these two members instead of "number".
    bool is_plain_uint = false;      // true: the token was digits only AND fits in a uint64
    std::uint64_t uint_value = 0;    // the exact value (only valid when is_plain_uint is true)
    bool is_uint_overflow = false;   // true: the token was digits only, but is larger than 2^64 - 1
};

// All fields of the input object: field name -> value.
// Example: the field  "num_samples": 10000  becomes the entry
//          fields["num_samples"] with number == 10000.
using Fields = std::map<std::string, JsonValue>;

// A parser reads text from left to right. "pos_" always points at the next
// character that has not been read yet.
class FlatJsonParser {
public:
    // The parser keeps a REFERENCE to the text (it does not copy it), so the
    // text must outlive the parser. That is the case in load_settings().
    explicit FlatJsonParser(const std::string& text) : text_(text) {}

    // Parses the whole text as one JSON object and returns its fields.
    // A valid object looks like:   { "key": value, "key": value, ... }
    Fields parse_object() {
        Fields fields;

        skip_whitespace();
        expect('{');
        skip_whitespace();

        if (!at_end() && text_[pos_] == '}') {
            ++pos_;  // an empty object "{}"
        } else {
            // Read "key": value pairs, separated by commas, until '}'.
            while (true) {
                skip_whitespace();
                const std::string key = parse_string();
                if (fields.count(key) != 0) {
                    fail("the key \"" + key + "\" appears more than once");
                }
                skip_whitespace();
                expect(':');
                skip_whitespace();
                fields[key] = parse_value();
                skip_whitespace();

                // After a value comes either ',' (another pair follows) or
                // '}' (the object is finished). Anything else is an error.
                if (at_end()) {
                    fail("the file ended before the closing '}'");
                }
                const char separator = text_[pos_++];
                if (separator == '}') {
                    break;
                }
                if (separator != ',') {
                    --pos_;  // step back so the error points at the bad character
                    fail("expected ',' or '}' after a value");
                }
            }
        }

        // Nothing but whitespace may follow the closing '}'.
        skip_whitespace();
        if (!at_end()) {
            fail("unexpected content after the closing '}'");
        }
        return fields;
    }

private:
    const std::string& text_;  // the text being parsed (not copied)
    std::size_t pos_ = 0;      // index of the next character to read

    // True when every character has been read.
    bool at_end() const { return pos_ >= text_.size(); }

    // Throws an error that tells the user where in the file the problem is.
    // "[[noreturn]]" tells the compiler that this function never returns
    // normally (it always throws), which silences some warnings.
    [[noreturn]] void fail(const std::string& message) const {
        // Work out the line and column of the current position by counting
        // the characters read so far.
        std::size_t line = 1;
        std::size_t column = 1;
        const std::size_t limit = std::min(pos_, text_.size());
        for (std::size_t i = 0; i < limit; ++i) {
            if (text_[i] == '\n') {
                ++line;
                column = 1;
            } else {
                ++column;
            }
        }
        throw std::runtime_error("line " + std::to_string(line) + ", column " +
                                 std::to_string(column) + ": " + message);
    }

    // Moves forward over spaces, tabs and line breaks, which JSON allows
    // between any two tokens.
    void skip_whitespace() {
        while (!at_end() && (text_[pos_] == ' ' || text_[pos_] == '\t' ||
                             text_[pos_] == '\n' || text_[pos_] == '\r')) {
            ++pos_;
        }
    }

    // Consumes the given character, or fails if something else is there.
    void expect(char wanted) {
        if (at_end() || text_[pos_] != wanted) {
            fail(std::string("expected '") + wanted + "'");
        }
        ++pos_;
    }

    // Parses a JSON string (the opening quote must be the next character).
    // Handles escape sequences such as \" and \n.
    std::string parse_string() {
        expect('"');
        std::string result;
        while (true) {
            if (at_end()) {
                fail("the file ended inside a string");
            }
            const char c = text_[pos_++];

            if (c == '"') {
                return result;  // the closing quote: the string is complete
            }
            // JSON does not allow raw control characters (like a line break)
            // inside a string. The cast to "unsigned char" is needed because
            // plain "char" may be negative for non-ASCII bytes.
            if (static_cast<unsigned char>(c) < 0x20) {
                --pos_;
                fail("control characters are not allowed inside a string");
            }
            if (c != '\\') {
                result.push_back(c);  // an ordinary character: keep it
                continue;
            }

            // A backslash starts an escape sequence such as \" or \n.
            if (at_end()) {
                fail("the file ended inside a string");
            }
            const char escaped = text_[pos_++];
            switch (escaped) {
                case '"':  result.push_back('"');  break;
                case '\\': result.push_back('\\'); break;
                case '/':  result.push_back('/');  break;
                case 'b':  result.push_back('\b'); break;
                case 'f':  result.push_back('\f'); break;
                case 'n':  result.push_back('\n'); break;
                case 'r':  result.push_back('\r'); break;
                case 't':  result.push_back('\t'); break;
                default:
                    --pos_;
                    fail("unsupported escape sequence in a string (\\u escapes are not supported)");
            }
        }
    }

    // Parses a JSON number following the official JSON grammar:
    //   -?(0|[1-9][0-9]*)(\.[0-9]+)?([eE][+-]?[0-9]+)?
    // In words: an optional minus, then either a single 0 or a non-zero digit
    // followed by more digits, then an optional fraction (a dot and at least
    // one digit), then an optional exponent (e or E, an optional sign and at
    // least one digit). So "0.5", "-3", "1e-2" and "12.5E+3" are valid, while
    // "05", ".5", "5." and "+5" are not.
    //
    // The result is stored in "value": value.number always receives the number
    // as a double. In addition, when the token is a plain unsigned integer
    // (digits only), the exact integer is stored in value.uint_value, so that
    // 64-bit identifiers such as goal_id are not rounded by the double.
    void parse_number(JsonValue& value) {
        const std::size_t start = pos_;
        bool plain_integer = true;  // stays true only for "digits only" tokens

        // Optional minus sign. A minus sign means the token is not an
        // unsigned integer.
        if (!at_end() && text_[pos_] == '-') {
            plain_integer = false;
            ++pos_;
        }
        if (at_end()) {
            fail("incomplete number");
        }

        // Integer part: a lone 0, or a non-zero digit followed by any digits.
        if (text_[pos_] == '0') {
            ++pos_;
        } else if (text_[pos_] >= '1' && text_[pos_] <= '9') {
            while (!at_end() && is_digit(text_[pos_])) {
                ++pos_;
            }
        } else {
            fail("invalid number");
        }

        // Optional fraction. A fraction means "not a plain integer", even for
        // "7.0": the user is asked to write whole numbers without a dot.
        if (!at_end() && text_[pos_] == '.') {
            plain_integer = false;
            ++pos_;
            if (at_end() || !is_digit(text_[pos_])) {
                fail("a digit is required after the decimal point");
            }
            while (!at_end() && is_digit(text_[pos_])) {
                ++pos_;
            }
        }

        // Optional exponent. Likewise "not a plain integer", even for "7e0".
        if (!at_end() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
            plain_integer = false;
            ++pos_;
            if (!at_end() && (text_[pos_] == '+' || text_[pos_] == '-')) {
                ++pos_;
            }
            if (at_end() || !is_digit(text_[pos_])) {
                fail("a digit is required in the exponent");
            }
            while (!at_end() && is_digit(text_[pos_])) {
                ++pos_;
            }
        }

        // The grammar check above guarantees the token is a valid number, so
        // strtod can convert it. A huge exponent such as 1e999 overflows to
        // infinity, which we reject.
        const std::string token = text_.substr(start, pos_ - start);
        const double as_double = std::strtod(token.c_str(), nullptr);
        if (!std::isfinite(as_double)) {
            pos_ = start;
            fail("the number \"" + token + "\" is out of range");
        }
        value.number = as_double;

        // Exact unsigned integer: convert the digits by hand, one at a time,
        // checking before every step that the result still fits in 64 bits.
        // (std::strtoull would also work, but the manual loop makes the
        // overflow check explicit and independent of the platform.)
        if (plain_integer) {
            const std::uint64_t kMax = UINT64_MAX;  // 2^64 - 1 = 18446744073709551615
            std::uint64_t exact = 0;
            bool overflow = false;
            for (const char digit_char : token) {
                const std::uint64_t digit = static_cast<std::uint64_t>(digit_char - '0');
                // exact * 10 + digit must not exceed kMax. Rearranged so that
                // the check itself can never overflow:
                //     exact <= (kMax - digit) / 10
                if (exact > (kMax - digit) / 10) {
                    overflow = true;
                    break;
                }
                exact = exact * 10 + digit;
            }
            if (overflow) {
                value.is_uint_overflow = true;
            } else {
                value.is_plain_uint = true;
                value.uint_value = exact;
            }
        }
    }

    // True for the characters '0' to '9'.
    static bool is_digit(char c) { return c >= '0' && c <= '9'; }

    // Parses one value: a string, a number or null. Anything else (true,
    // false, arrays, nested objects) is rejected, because the input file never
    // needs them. Whether a null is acceptable for a particular field is
    // decided later, by the code that reads that field.
    JsonValue parse_value() {
        if (at_end()) {
            fail("the file ended where a value was expected");
        }
        JsonValue value;
        const char c = text_[pos_];
        if (c == '"') {
            value.is_string = true;
            value.text = parse_string();
        } else if (c == '-' || is_digit(c)) {
            parse_number(value);
        } else if (text_.compare(pos_, 4, "null") == 0) {
            // compare() returns 0 when the next four characters are "null".
            value.is_null = true;
            pos_ += 4;
        } else {
            fail("only strings, numbers and null are supported as values");
        }
        return value;
    }
};

// Everything the program needs to know, after the input file was read and
// checked. The rest of the program only ever looks at this struct, never at
// the raw JSON.
struct Settings {
    std::uint64_t goal_id = 0;         // mandatory in the file; copied into the schema file
    double decay_rate = 0.0;           // see "THE INPUT FILE" at the top
    double certainty_threshold = 0.0;  // optional in the file, default 0
    std::uint64_t num_samples = 0;     // how many samples to generate
    bool has_max_games = false;        // true if the file contains "max_games"
    std::uint64_t max_games = 0;       // only meaningful when has_max_games is true
    std::string samples_file;          // path of the samples output
    bool has_schema_file = false;      // false: schema_file missing or null, skip the schema
    std::string schema_file;           // path of the schema output (only used when has_schema_file)
};

// Reads a number field from the parsed input.
//   * If the field is present it must be a number, and its value is returned.
//   * If it is missing: for a required field this is an error, for an
//     optional one the fallback value is returned.
double get_number(const Fields& fields, const std::string& key, bool required,
                  double fallback) {
    const auto it = fields.find(key);  // "find" looks the key up in the map
    if (it == fields.end()) {          // end() means "not found"
        if (required) {
            throw std::runtime_error("missing required field \"" + key + "\"");
        }
        return fallback;
    }
    if (it->second.is_null) {
        throw std::runtime_error("the field \"" + key +
                                 "\" must be a number, but null was given");
    }
    if (it->second.is_string) {
        throw std::runtime_error("the field \"" + key +
                                 "\" must be a number, but a string was given");
    }
    return it->second.number;
}

// Reads a required string field from the parsed input. It must not be empty.
std::string get_string(const Fields& fields, const std::string& key) {
    const auto it = fields.find(key);
    if (it == fields.end()) {
        throw std::runtime_error("missing required field \"" + key + "\"");
    }
    if (it->second.is_null) {
        throw std::runtime_error("the field \"" + key +
                                 "\" must be a string, but null was given");
    }
    if (!it->second.is_string) {
        throw std::runtime_error("the field \"" + key +
                                 "\" must be a string, but a number was given");
    }
    if (it->second.text.empty()) {
        throw std::runtime_error("the field \"" + key + "\" must not be empty");
    }
    return it->second.text;
}

// Reads an OPTIONAL string field from the parsed input.
//   * Missing field or null value: returns false (the caller skips whatever
//     the field would have enabled) and leaves "out" untouched.
//   * A string: stored in "out" and true is returned. As for required
//     strings, an empty string is an error.
//   * Anything else (a number): an error.
bool get_optional_string(const Fields& fields, const std::string& key,
                         std::string& out) {
    const auto it = fields.find(key);
    if (it == fields.end() || it->second.is_null) {
        return false;
    }
    out = get_string(fields, key);  // reuses the checks for strings
    return true;
}

// Reads a REQUIRED unsigned 64-bit integer field (used for goal_id).
//
// Unlike get_number() this does not go through a double, because a double
// cannot represent every 64-bit integer. It uses the exact value the parser
// kept (JsonValue::uint_value) and accepts the full range 0 .. 2^64 - 1.
// Every other kind of value is an error with a message that says what is wrong:
//   * missing field                  -> "missing required field"
//   * null or a string               -> wrong type
//   * negative, fraction, exponent   -> "must be a whole number written as plain digits"
//   * larger than 2^64 - 1           -> out of range
std::uint64_t get_uint64(const Fields& fields, const std::string& key) {
    const auto it = fields.find(key);
    if (it == fields.end()) {
        throw std::runtime_error("missing required field \"" + key + "\"");
    }
    const JsonValue& value = it->second;
    if (value.is_null) {
        throw std::runtime_error("the field \"" + key +
                                 "\" must be an unsigned integer, but null was given");
    }
    if (value.is_string) {
        throw std::runtime_error("the field \"" + key +
                                 "\" must be an unsigned integer, but a string was given");
    }
    if (value.is_uint_overflow) {
        throw std::runtime_error("the field \"" + key +
                                 "\" is too large: the maximum is 18446744073709551615 (2^64 - 1)");
    }
    if (!value.is_plain_uint) {
        throw std::runtime_error("the field \"" + key +
                                 "\" must be a whole number between 0 and 18446744073709551615, "
                                 "written as plain digits (no minus sign, decimal point or exponent)");
    }
    return value.uint_value;
}

// Turns a number from the file into a count. It must be a whole number
// between 1 and 2^53 (above 2^53 a double can no longer represent every whole
// number exactly, so larger values would silently be rounded).
std::uint64_t to_count(double value, const std::string& key) {
    // "!(value >= 1.0)" is written this way on purpose: it is also true when
    // value is NaN, which a plain "value < 1.0" would let through.
    if (!(value >= 1.0) || value != std::floor(value) ||
        value > 9007199254740992.0) {
        throw std::runtime_error("the field \"" + key +
                                 "\" must be a whole number >= 1 (and at most 2^53)");
    }
    return static_cast<std::uint64_t>(value);
}

// Reads the input file, parses it and checks every field. Throws a
// std::runtime_error with a readable message if anything is wrong.
Settings load_settings(const std::string& path) {
    // ---- Read the whole file into one string --------------------------------
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw std::runtime_error("cannot open the file for reading");
    }
    std::ostringstream buffer;
    buffer << in.rdbuf();  // copies the entire file into the buffer
    std::string text = buffer.str();

    // Some editors (notably on Windows) put an invisible UTF-8 "byte order
    // mark" (the three bytes EF BB BF) at the start of a file. It is not part
    // of the JSON, so remove it.
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
        static_cast<unsigned char>(text[1]) == 0xBB &&
        static_cast<unsigned char>(text[2]) == 0xBF) {
        text.erase(0, 3);
    }

    // ---- Parse the text into fields ------------------------------------------
    FlatJsonParser parser(text);
    const Fields fields = parser.parse_object();

    // ---- Warn about unknown keys ---------------------------------------------
    // An unknown key is most likely a typo (for example "decay_rte"), and the
    // program would otherwise silently ignore it. A warning is printed, but
    // the program carries on.
    static const char* const known_keys[] = {"goal_id",      "decay_rate",
                                             "certainty_threshold",
                                             "num_samples",  "max_games",
                                             "samples_file", "schema_file"};
    for (const auto& field : fields) {
        bool known = false;
        for (const char* key : known_keys) {
            if (field.first == key) {
                known = true;
            }
        }
        if (!known) {
            std::cerr << "[warn] ignoring unknown field \"" << field.first
                      << "\" in the input file\n";
        }
    }

    // ---- Read and check every field ------------------------------------------
    Settings settings;

    // goal_id: required, an unsigned 64-bit integer (0 .. 2^64 - 1). Any value
    // of that range is valid, so there is no further range check. It is not
    // used while generating samples; it only ends up in the schema file.
    settings.goal_id = get_uint64(fields, "goal_id");

    // decay_rate: required, between 0 and 1, both included.
    settings.decay_rate = get_number(fields, "decay_rate", true, 0.0);
    if (settings.decay_rate < 0.0 || settings.decay_rate > 1.0) {
        throw std::runtime_error(
            "\"decay_rate\" must be between 0 and 1 (both included), got " +
            format_number(settings.decay_rate));
    }

    // certainty_threshold: optional (default 0), at least 0 and strictly below 1.
    // Samples with a certainty less than or equal to it are discarded. It must
    // stay below 1 because the winning move always has certainty 1; with a
    // threshold of 1 or more, that sample would be discarded too.
    settings.certainty_threshold = get_number(fields, "certainty_threshold", false, 0.0);
    if (settings.certainty_threshold < 0.0 || settings.certainty_threshold >= 1.0) {
        throw std::runtime_error(
            "\"certainty_threshold\" must be at least 0 and less than 1, got " +
            format_number(settings.certainty_threshold));
    }

    // num_samples: required, a whole number >= 1.
    settings.num_samples =
        to_count(get_number(fields, "num_samples", true, 0.0), "num_samples");

    // max_games: optional. Its presence is what switches the cap on.
    if (fields.count("max_games") != 0) {
        settings.has_max_games = true;
        settings.max_games =
            to_count(get_number(fields, "max_games", true, 0.0), "max_games");
    }

    // samples_file: required and non-empty.
    settings.samples_file = get_string(fields, "samples_file");

    // schema_file: optional. When it is missing or null, no schema is written.
    // When it is given it must differ from samples_file (otherwise one file
    // would overwrite the other).
    settings.has_schema_file =
        get_optional_string(fields, "schema_file", settings.schema_file);
    if (settings.has_schema_file && settings.samples_file == settings.schema_file) {
        throw std::runtime_error(
            "\"samples_file\" and \"schema_file\" must be different files");
    }

    return settings;
}

// =============================================================================
// Part 3: playing random games
// =============================================================================

// A board is 9 squares, counted row by row from the top left:
//     0 1 2
//     3 4 5
//     6 7 8
// A square holds 0 when empty, 1 when it has a piece of player 0 and 2 when
// it has a piece of player 1 (that is: player number + 1).
//
// std::array<std::uint8_t, 9> is a fixed-size array of nine small integers
// (uint8_t is an unsigned integer that takes 1 byte). Using a tiny type keeps
// boards small, and copying a board is cheap.
using Board = std::array<std::uint8_t, kSquares>;

// The eight winning lines: 3 rows, 3 columns and 2 diagonals. Each line lists
// the three squares that must belong to the same player.
constexpr int kLines[8][3] = {{0, 1, 2}, {3, 4, 5}, {6, 7, 8},   // rows
                              {0, 3, 6}, {1, 4, 7}, {2, 5, 8},   // columns
                              {0, 4, 8}, {2, 4, 6}};             // diagonals

// True if the given player (0 or 1) owns all three squares of some line.
bool has_won(const Board& board, int player) {
    const std::uint8_t mark = static_cast<std::uint8_t>(player + 1);
    for (const auto& line : kLines) {
        if (board[line[0]] == mark && board[line[1]] == mark &&
            board[line[2]] == mark) {
            return true;
        }
    }
    return false;
}

// One move of a game, remembered together with the board as it was before
// the move (that board is what the sample will describe).
struct Move {
    int player;          // who moved: 0 or 1
    int square;          // where they moved: 0..8
    Board board_before;  // the board right before this move was played
};

// Everything we need to know about a finished game.
struct GameResult {
    int winner = -1;        // 0 or 1, or -1 when the game was a draw
    int first_player = 0;   // which player moved first (0 or 1)
    std::vector<Move> moves;  // every move, in the order they were played
};

// Plays one complete game with purely random moves and returns what happened.
// "rng" is the random number generator, passed by reference so that every
// game continues the same random sequence instead of restarting it.
GameResult play_random_game(std::mt19937_64& rng) {
    GameResult result;
    result.moves.reserve(kSquares);  // a game has at most 9 moves: reserve the memory once

    Board board{};  // "{}" fills the whole board with 0, which means empty

    // Pick who starts: a uniformly random 0 or 1.
    int current = std::uniform_int_distribution<int>(0, 1)(rng);
    result.first_player = current;

    // A board has 9 squares, so a game lasts at most 9 turns.
    for (int turn = 0; turn < kSquares; ++turn) {
        // Collect the empty squares...
        int empty_squares[kSquares];
        int empty_count = 0;
        for (int s = 0; s < kSquares; ++s) {
            if (board[s] == 0) {
                empty_squares[empty_count++] = s;
            }
        }
        // ...and pick one of them, each with the same probability.
        const int chosen = empty_squares[std::uniform_int_distribution<int>(
            0, empty_count - 1)(rng)];

        // Remember the move together with the board BEFORE it is played,
        // then play it.
        result.moves.push_back(Move{current, chosen, board});
        board[chosen] = static_cast<std::uint8_t>(current + 1);

        // Did that move win the game? If so, stop playing.
        if (has_won(board, current)) {
            result.winner = current;
            break;
        }
        current = 1 - current;  // the other player is next (0 <-> 1)
    }
    // If the loop ended without a winner, the board is full: a draw, and
    // result.winner is still -1.
    return result;
}

// =============================================================================
// Part 4: turning a won game into samples
// =============================================================================

// One training sample, in the form it is later written to the samples file.
struct Sample {
    double certainty = 0.0;                // in (0, 1]
    int square = 0;                        // the square the winner played (0..8)
    std::array<int, kSquares> attributes;  // the 9 true attribute indices, ascending
};

// Builds the sample for one move of the winner.
//   move       the move (with the board as it was before the move)
//   winner     which player won the game (0 or 1)
//   certainty  the certainty this sample gets
Sample encode_sample(const Move& move, int winner, double certainty) {
    // A move can only be played on an empty square, so this must hold. It is
    // checked on purpose, to catch a bug in this program instead of silently
    // writing wrong data. (std::logic_error is the standard way to report "the
    // programmer made a mistake", as opposed to bad user input.)
    if (move.board_before[move.square] != 0) {
        throw std::logic_error("internal error: a move was played on an occupied square");
    }

    Sample sample;
    sample.certainty = certainty;
    sample.square = move.square;

    // A square is a "friend" if it holds a piece of the winner (the player who
    // is moving), and an "enemy" if it holds a piece of the other player.
    const std::uint8_t friend_mark = static_cast<std::uint8_t>(winner + 1);
    for (int s = 0; s < kSquares; ++s) {
        const std::uint8_t cell = move.board_before[s];
        int state;
        if (cell == 0) {
            state = kStateEmpty;
        } else if (cell == friend_mark) {
            state = kStateFriend;  // a piece of the winner (the one moving)
        } else {
            state = kStateEnemy;   // a piece of the loser
        }
        // Exactly one index per square: 3*s + state. Because s grows from 0
        // to 8, the nine indices come out already in ascending order.
        sample.attributes[s] = kStatesPerSquare * s + state;
    }
    return sample;
}

// Turns a won game into samples, returned in the order the moves were played.
//
// Walking backwards from the winning move, the certainty starts at 1 and is
// multiplied by decay_rate after every winner move. A sample is dropped when
// its certainty is less than or equal to certainty_threshold (so a certainty
// of 0 is always dropped); every dropped sample is counted
// in "discarded" (which is passed by reference, so the caller sees the count).
//
// Example with decay_rate = 0.5 and a winner who made 3 moves:
//     winning (last) move       certainty 1
//     the move before it        certainty 0.5
//     the first winner move     certainty 0.25
// The loser's moves in between are skipped and do not use up any decay.
std::vector<Sample> make_samples(const GameResult& game, double decay_rate,
                                 double certainty_threshold,
                                 std::uint64_t& discarded) {
    std::vector<Sample> kept;
    double certainty = 1.0;

    // "i-- > 0" walks i from moves.size()-1 down to 0 (with an unsigned index
    // a plain "i >= 0" test would never become false).
    for (std::size_t i = game.moves.size(); i-- > 0;) {
        const Move& move = game.moves[i];
        if (move.player != game.winner) {
            continue;  // the loser's moves are never logged
        }

        // Keep the sample only if its certainty is strictly above the
        // threshold; anything less than or equal to it is discarded. The
        // threshold is never negative, so this single test also discards every
        // certainty of exactly 0 (which appears when decay_rate is 0, or
        // after many decays), even when the threshold itself is 0.
        if (certainty > certainty_threshold) {
            kept.push_back(encode_sample(move, game.winner, certainty));
        } else {
            ++discarded;
        }

        // The next (earlier) winner move is less certain.
        certainty *= decay_rate;
    }

    // We collected the samples from last move to first move; put them back
    // into the order the moves were played.
    std::reverse(kept.begin(), kept.end());
    return kept;
}

// =============================================================================
// Part 5: writing the output files
// =============================================================================

// Writes one sample as one line of the samples file, for example:
//     [0.5, ["square_3"], [2, 4, 6, 9, 14, 16, 18, 21, 24]]
// The samples file is written as the program goes (instead of being kept in
// memory until the end), so a huge num_samples does not need a huge amount of
// memory. Elements of a JSON array are separated by commas, so every sample
// except the first one is preceded by ",\n"; "first" tells us whether this is
// the first sample.
void write_sample(std::ostream& out, const Sample& sample, bool first) {
    if (!first) {
        out << ",\n";
    }
    out << "    [" << format_number(sample.certainty) << ", [\""
        << label_for(sample.square) << "\"], [";
    for (std::size_t i = 0; i < sample.attributes.size(); ++i) {
        if (i != 0) {
            out << ", ";
        }
        out << sample.attributes[i];
    }
    out << "]]";
}

// A sorted list of attribute indices without repetitions. The schema file
// requires every group to be kept this way.
using IndexSet = std::vector<int>;

// Sorts an index list and removes repeats (std::unique moves repeats to the
// end and returns where they start; erase then cuts them off). Every group
// goes through this function, so the "sorted, no repeats" rule of the schema
// is enforced in one place.
IndexSet normalised(IndexSet indices) {
    std::sort(indices.begin(), indices.end());
    indices.erase(std::unique(indices.begin(), indices.end()), indices.end());
    return indices;
}

// The attribute index of "square s is in state t": 3*s + t. This is THE
// formula of the encoding (see "ATTRIBUTE ENCODING" at the top). Every group
// below is built from it, so the groups can never disagree with the indices
// that the samples contain.
constexpr int attribute_index(int square, int state) {
    return kStatesPerSquare * square + state;
}

// All attribute indices (empty, enemy and friend) of the given squares.
// This is only used for "y", where a label names ALL three indices of its
// square. It must NOT be used for "x" groups (see "WHY WHOLE-SQUARE GROUPS
// WERE REMOVED" at the top of this file).
// Example: indices_of_squares({0, 4}) gives [0, 1, 2, 12, 13, 14].
IndexSet indices_of_squares(std::initializer_list<int> squares) {
    IndexSet indices;
    for (int square : squares) {
        for (int state = 0; state < kStatesPerSquare; ++state) {
            indices.push_back(attribute_index(square, state));
        }
    }
    return normalised(indices);
}

// The three states in the order of their offsets t = 0, 1, 2. The names are
// the last part of every "x" group name ("row_1_empty", "sq_5_friend", ...).
constexpr const char* kStateNames[kStatesPerSquare] = {"empty", "enemy", "friend"};
static_assert(kStateEmpty == 0 && kStateEnemy == 1 && kStateFriend == 2,
              "kStateNames must be listed in the order of the state offsets");

// How many sets of squares of each kind the schema uses (see make_square_sets).
// A set of squares times the three states gives the groups of the schema.
constexpr int kLineCount = 8;      // 3 rows, 3 columns, 2 diagonals
constexpr int kNotSetCount = 6;    // not_row_1..3 and not_col_1..3
constexpr int kCombinedCount = 2;  // diag_1_not_col_1 and diag_2_not_row_1
constexpr int kSquareSetCount = kSquares;  // sq_1 .. sq_9

// A named set of board squares (0..8), sorted ascending without repeats.
// An "x" group is such a set combined with one state.
struct SquareSet {
    std::string name;  // "row_1", "not_col_2", "diag_1_not_col_1", "sq_5", ...
    IndexSet squares;  // the squares in the set
};

// The union of two sets of squares: every square in at least one of them,
// each only once, sorted. Example: [0, 4, 8] united with [1, 2] -> [0, 1, 2, 4, 8].
IndexSet union_of(const IndexSet& a, const IndexSet& b) {
    IndexSet all = a;
    all.insert(all.end(), b.begin(), b.end());
    return normalised(all);
}

// Builds all 25 sets of squares, in a fixed order:
//   8 lines          row_1, row_2, row_3, col_1, col_2, col_3, diag_1, diag_2
//   6 "not" sets     not_row_1, not_row_2, not_row_3, not_col_1, not_col_2, not_col_3
//   2 combined sets  diag_1_not_col_1, diag_2_not_row_1
//   9 single squares sq_1 .. sq_9
// Nothing is typed in by hand: the squares come from the row-major numbering
// (square = 3 * row + column), so
//   row r      : squares 3r, 3r+1, 3r+2   (row_1 = 0,1,2   row_2 = 3,4,5   row_3 = 6,7,8)
//   column c   : squares c, c+3, c+6      (col_1 = 0,3,6   col_2 = 1,4,7   col_3 = 2,5,8)
//   diagonal 1 : squares 4i for i = 0..2  (0, 4, 8)
//   diagonal 2 : squares 2 + 2i           (2, 4, 6)
//   not_row_i  : the squares of every row except row i (union of the other rows)
//   not_col_i  : the squares of every column except column i
//   diag_1_not_col_1 : union of diag_1 and not_col_1
//   diag_2_not_row_1 : union of diag_2 and not_row_1
std::vector<SquareSet> make_square_sets() {
    // ---- the 8 lines ------------------------------------------------------------
    IndexSet row[3];
    IndexSet col[3];
    IndexSet diag_1;
    IndexSet diag_2;
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            row[i].push_back(3 * i + j);  // row i, column j
            col[i].push_back(i + 3 * j);  // column i, row j
        }
        diag_1.push_back(4 * i);
        diag_2.push_back(2 + 2 * i);
    }

    // ---- the "not" sets: everything except one row / one column ---------------
    // not_row[i] is the union of the two rows that are not row i; not_col[i]
    // works the same for columns.
    IndexSet not_row[3];
    IndexSet not_col[3];
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            if (j != i) {
                not_row[i] = union_of(not_row[i], row[j]);
                not_col[i] = union_of(not_col[i], col[j]);
            }
        }
    }

    // ---- put the sets in their fixed order ---------------------------------------
    std::vector<SquareSet> sets;
    for (int i = 0; i < 3; ++i) {
        sets.push_back({"row_" + std::to_string(i + 1), row[i]});
    }
    for (int i = 0; i < 3; ++i) {
        sets.push_back({"col_" + std::to_string(i + 1), col[i]});
    }
    sets.push_back({"diag_1", diag_1});
    sets.push_back({"diag_2", diag_2});
    for (int i = 0; i < 3; ++i) {
        sets.push_back({"not_row_" + std::to_string(i + 1), not_row[i]});
    }
    for (int i = 0; i < 3; ++i) {
        sets.push_back({"not_col_" + std::to_string(i + 1), not_col[i]});
    }
    sets.push_back({"diag_1_not_col_1", union_of(diag_1, not_col[0])});
    sets.push_back({"diag_2_not_row_1", union_of(diag_2, not_row[0])});
    for (int square = 0; square < kSquares; ++square) {
        sets.push_back({"sq_" + std::to_string(square + 1), IndexSet{square}});
    }
    return sets;
}

// One named group of the schema's "x" object.
struct Group {
    std::string name;
    IndexSet indices;
};

// Builds all 75 "x" groups, in a fixed order (so the file is byte-identical on
// every run): the 25 sets of squares from make_square_sets() in their order,
// and for each set the states empty, enemy, friend. The name of a group is
// "<set>_<state>" and its indices are 3*s + t for every square s of the set,
// where t is the state's offset (0 empty, 1 enemy, 2 friend).
//
// Examples: row_1 is squares 0, 1, 2, so row_1_empty is [0, 3, 6] and
// row_1_friend is [2, 5, 8]; sq_5 is square 4, so sq_5_empty is [12].
//
// Every group is tied to ONE state, so a sample (which holds exactly one
// state per square) overlaps it only when the board really has that state on
// one of the group's squares. This is what makes the groups usable for
// splitting, unlike the old whole-square groups.
std::vector<Group> make_x_groups() {
    std::vector<Group> groups;
    for (const SquareSet& set : make_square_sets()) {
        for (int state = 0; state < kStatesPerSquare; ++state) {
            IndexSet indices;
            for (int square : set.squares) {
                indices.push_back(attribute_index(square, state));
            }
            groups.push_back({set.name + "_" + kStateNames[state], normalised(indices)});
        }
    }
    return groups;
}

// Checks the rules the schema loader and the learner rely on. If one of them
// is broken, the program stops with an error instead of writing a schema that
// would silently make the learner find no valid split. These are programming
// errors (the groups are generated, not read from the user), so a
// std::logic_error is the right exception; main() catches it and exits with 1.
//   * there are exactly 75 groups (25 sets of squares times 3 states: 24 line
//     groups, 24 "not" / combined groups and 27 square groups),
//   * every group is non-empty, strictly ascending (so sorted with no
//     repeats) and every index lies in [0, 26],
//   * group names are unique,
//   * no group name equals a key of "y" ("x" and "y" must share no keys).
void check_x_groups(const std::vector<Group>& groups) {
    constexpr std::size_t kExpectedGroups = static_cast<std::size_t>(
        (kLineCount + kNotSetCount + kCombinedCount + kSquareSetCount) * kStatesPerSquare);
    if (groups.size() != kExpectedGroups) {
        throw std::logic_error("schema: expected " + std::to_string(kExpectedGroups) +
                               " x groups, got " + std::to_string(groups.size()));
    }

    std::set<std::string> names;
    for (const Group& group : groups) {
        if (!names.insert(group.name).second) {
            throw std::logic_error("schema: duplicate x group name '" + group.name + "'");
        }
        for (int s = 0; s < kSquares; ++s) {
            if (group.name == label_for(s)) {
                throw std::logic_error("schema: x group '" + group.name +
                                       "' has the same name as a y key");
            }
        }
        if (group.indices.empty()) {
            throw std::logic_error("schema: x group '" + group.name + "' is empty");
        }
        for (std::size_t i = 0; i < group.indices.size(); ++i) {
            const int index = group.indices[i];
            if (index < 0 || index >= kSquares * kStatesPerSquare) {
                throw std::logic_error("schema: x group '" + group.name +
                                       "' has an index outside [0, 26]");
            }
            if (i > 0 && group.indices[i - 1] >= index) {
                throw std::logic_error("schema: x group '" + group.name +
                                       "' is not strictly ascending");
            }
        }
    }
}

// Writes an index set as JSON text, for example "[0, 1, 2]".
std::string array_text(const IndexSet& indices) {
    std::string text = "[";
    for (std::size_t i = 0; i < indices.size(); ++i) {
        if (i != 0) {
            text += ", ";
        }
        text += std::to_string(indices[i]);
    }
    text += "]";
    return text;
}

// Writes the schema: the description of the attribute indices plus the goal
// this dataset belongs to. For a given goal_id the output is the same on every
// run.
//
//   "goal_id" the goal_id from the input file, written as a plain unsigned
//             integer. It is the FIRST field of the file, and the only part of
//             the schema that comes from the input file; everything else is
//             fixed.
//   "x"       the 75 state-specific groups (24 line groups "<line>_<state>",
//             24 "not" / combined groups such as "not_row_1_friend", and 27
//             square groups "sq_<k>_<state>"). The learner routes a
//             sample LEFT when it shares at least one index with the group and
//             RIGHT otherwise. See "THE X GROUPS" at the top of this file for
//             the full explanation, and for why a group must never hold all
//             three states of a square.
//   "y"       for every label, the three indices of the square it names. (All
//             three states ARE wanted here: "y" names the move, it is not a
//             test on the board.)
//   "args"    the list of all labels.
//
// The groups are computed from the squares, sets and states instead of being
// typed in by hand (see make_x_groups), so they can never disagree with the
// "3 * square + state" formula. They are validated before anything is written.
void write_schema(std::ostream& out, std::uint64_t goal_id) {
    // The groups, in their fixed order, checked against the schema rules.
    const std::vector<Group> groups = make_x_groups();
    check_x_groups(groups);

    // ---- "goal_id" ------------------------------------------------------------
    // The first field of the file. It is written as an integer: std::to_string
    // on a uint64 prints every digit exactly (no scientific notation, no
    // rounding), so the full range up to 18446744073709551615 round-trips.
    // The comma after the value is needed because "x" follows it.
    out << "{\n    \"goal_id\": " << std::to_string(goal_id) << ",\n";

    // ---- "x" ------------------------------------------------------------------
    // One group per line, for example   "row_1_empty": [0, 3, 6]
    out << "    \"x\": {\n";
    for (std::size_t i = 0; i < groups.size(); ++i) {
        // Every line ends with a comma except the last one (JSON does not
        // allow a comma after the last element).
        out << "        \"" << groups[i].name << "\": "
            << array_text(groups[i].indices)
            << (i + 1 < groups.size() ? ",\n" : "\n");
    }

    // ---- "y" ------------------------------------------------------------------
    out << "    },\n    \"y\": {\n";
    for (int s = 0; s < kSquares; ++s) {
        out << "        \"" << label_for(s) << "\": "
            << array_text(indices_of_squares({s}))
            << (s + 1 < kSquares ? ",\n" : "\n");
    }

    // ---- "args" ---------------------------------------------------------------
    out << "    },\n    \"args\": [[";
    for (int s = 0; s < kSquares; ++s) {
        if (s != 0) {
            out << ", ";
        }
        out << "\"" << label_for(s) << "\"";
    }
    // "args" is now the last field, so there is no comma after it.
    out << "]]\n}\n";
}

// =============================================================================
// Part 6: statistics and the main program
// =============================================================================

// Counters that are updated while the program runs and shown in the progress
// lines and the final summary.
struct Stats {
    std::uint64_t games_played = 0;
    std::uint64_t draws = 0;
    std::uint64_t wins_by_first_mover = 0;
    std::uint64_t wins_by_second_mover = 0;
    std::uint64_t samples_written = 0;
    std::uint64_t discarded_by_certainty = 0;  // dropped: certainty <= threshold
    std::uint64_t truncated = 0;               // dropped: dataset was already full
};

// Formats "part / whole" as a percentage with one decimal, e.g. "42.5%".
// Returns "0.0%" when whole is 0, to avoid dividing by zero.
std::string percent(std::uint64_t part, std::uint64_t whole) {
    char buffer[32];
    const double value =
        whole == 0 ? 0.0 : 100.0 * static_cast<double>(part) / static_cast<double>(whole);
    std::snprintf(buffer, sizeof buffer, "%.1f%%", value);
    return std::string(buffer);
}

// The real program. It returns the exit code (see "EXIT CODES" at the top).
// It is a separate function so that main() can wrap it in a single
// try/catch for any unexpected error.
int run(const std::string& input_path) {
    using Clock = std::chrono::steady_clock;  // a clock that never jumps backwards
    const auto start_time = Clock::now();

    // ---- 1. Read and validate the input file -------------------------------
    Settings settings;
    try {
        settings = load_settings(input_path);
    } catch (const std::exception& error) {
        std::cerr << "[error] invalid input file '" << input_path
                  << "': " << error.what() << "\n";
        return 1;
    }

    // Echo the settings, so the log shows exactly what this run used.
    std::clog << "[info] settings:\n"
              << "[info]   goal_id             = " << settings.goal_id << "\n"
              << "[info]   decay_rate          = " << format_number(settings.decay_rate) << "\n"
              << "[info]   certainty_threshold = " << format_number(settings.certainty_threshold) << "\n"
              << "[info]   num_samples         = " << settings.num_samples << "\n"
              << "[info]   max_games           = ";
    if (settings.has_max_games) {
        std::clog << settings.max_games << "\n";
    } else {
        std::clog << "no limit\n";
    }
    std::clog << "[info]   samples_file       = " << settings.samples_file << "\n"
              << "[info]   schema_file        = "
              << (settings.has_schema_file ? settings.schema_file
                                           : std::string("(none, schema skipped)"))
              << "\n";

    // ---- 2. Open the output files before doing any work ---------------------
    // So a wrong path is reported immediately, not after a long run.
    // std::ios::trunc means "if the file already exists, empty it first".
    std::ofstream samples_out(settings.samples_file, std::ios::out | std::ios::trunc);
    if (!samples_out) {
        std::cerr << "[error] cannot open '" << settings.samples_file
                  << "' for writing\n";
        return 1;
    }

    // The schema file is only opened when one was asked for. A path that is
    // given but cannot be opened is still an error (it is most likely a typo
    // in the path, and silently skipping it would hide that).
    std::ofstream schema_out;
    if (settings.has_schema_file) {
        schema_out.open(settings.schema_file, std::ios::out | std::ios::trunc);
        if (!schema_out) {
            std::cerr << "[error] cannot open '" << settings.schema_file
                      << "' for writing\n";
            return 1;
        }
    }

    // ---- 3. Write the schema, if one was asked for --------------------------
    // The schema is constant for a given goal_id; the goal_id from the input
    // file is passed in so that it is written as the schema's "goal_id" field.
    if (settings.has_schema_file) {
        write_schema(schema_out, settings.goal_id);
        schema_out.close();  // close() flushes everything to disk
        if (!schema_out) {   // a stream converts to false if any write failed
            std::cerr << "[error] failed while writing '" << settings.schema_file << "'\n";
            return 1;
        }
        std::clog << "[info] schema written to '" << settings.schema_file << "'\n";
    } else {
        std::clog << "[info] no schema_file given, schema file skipped\n";
    }

    // ---- 4. Set up the random number generator -----------------------------
    // std::mt19937_64 is a high quality pseudo-random generator (the
    // "Mersenne Twister"). It must be given a starting value, called the seed.
    // The seed comes from std::random_device (the operating system's source
    // of randomness); eight of its values are mixed together by std::seed_seq
    // so that the games differ on every run. (On a few very old platforms
    // std::random_device is not truly random; modern Linux, macOS and Windows
    // compilers are fine.)
    std::random_device device;
    std::seed_seq seed{device(), device(), device(), device(),
                       device(), device(), device(), device()};
    std::mt19937_64 rng(seed);

    // ---- 5. Play games until the dataset is full ---------------------------
    Stats stats;
    bool cap_reached = false;        // becomes true if max_games stops the run
    auto last_report = Clock::now(); // when the last progress line was printed

    // The samples file is a JSON array: open it now, add the samples as they
    // come, and close it in step 6.
    samples_out << "[\n";

    std::clog << "[info] playing games...\n";
    while (stats.samples_written < settings.num_samples) {
        // Stop if the safety cap on the number of games has been reached.
        if (settings.has_max_games && stats.games_played >= settings.max_games) {
            cap_reached = true;
            break;
        }

        const GameResult game = play_random_game(rng);
        ++stats.games_played;

        if (game.winner < 0) {
            ++stats.draws;  // drawn games produce no samples
        } else {
            // Count who won: the player who moved first or the other one.
            if (game.winner == game.first_player) {
                ++stats.wins_by_first_mover;
            } else {
                ++stats.wins_by_second_mover;
            }

            // Turn the winner's moves into samples (certainty and the
            // certainty_threshold filter are applied inside make_samples).
            std::vector<Sample> samples =
                make_samples(game, settings.decay_rate, settings.certainty_threshold,
                             stats.discarded_by_certainty);

            // The last game may produce more samples than are still needed.
            // Keep the LAST ones (the ones closest to the win, with the
            // highest certainty) and drop the earliest, so the dataset ends
            // with exactly num_samples samples.
            const std::uint64_t remaining = settings.num_samples - stats.samples_written;
            if (samples.size() > remaining) {
                const std::size_t surplus = samples.size() - static_cast<std::size_t>(remaining);
                stats.truncated += surplus;
                samples.erase(samples.begin(),
                              samples.begin() + static_cast<std::ptrdiff_t>(surplus));
            }

            // Write the samples to the file.
            for (const Sample& sample : samples) {
                write_sample(samples_out, sample, stats.samples_written == 0);
                ++stats.samples_written;
            }
        }

        // Print a progress line, but at most once every two seconds so long
        // runs show that they are alive without flooding the terminal.
        const auto now = Clock::now();
        if (now - last_report >= std::chrono::seconds(2)) {
            last_report = now;
            std::clog << "[info] progress: " << stats.games_played << " games ("
                      << stats.draws << " draws), " << stats.samples_written << " / "
                      << settings.num_samples << " samples ("
                      << percent(stats.samples_written, settings.num_samples)
                      << "), " << stats.discarded_by_certainty
                      << " discarded by certainty\n";
        }
    }

    // ---- 6. Finish the samples file ----------------------------------------
    // Close the JSON array. The elements were written without a trailing
    // newline, so add one first when at least one sample exists. With zero
    // samples the file is just "[" and "]", which is still valid JSON.
    samples_out << (stats.samples_written == 0 ? "]\n" : "\n]\n");
    samples_out.close();
    if (!samples_out) {
        std::cerr << "[error] failed while writing '" << settings.samples_file << "'\n";
        return 1;
    }

    // ---- 7. Report -----------------------------------------------------------
    const double seconds =
        std::chrono::duration<double>(Clock::now() - start_time).count();
    const std::uint64_t decisive = stats.wins_by_first_mover + stats.wins_by_second_mover;

    // If the cap stopped the run, say so loudly on cerr. The samples that were
    // collected are still in the file, but there are fewer than requested.
    if (cap_reached) {
        std::cerr << "[error] reached max_games (" << settings.max_games
                  << ") with only " << stats.samples_written << " of "
                  << settings.num_samples << " samples collected\n"
                  << "[warn] '" << settings.samples_file
                  << "' contains fewer samples than requested\n";
    }

    // The final summary goes to cout.
    std::cout << "---------------------------------------------\n"
              << "Haunt summary\n"
              << "---------------------------------------------\n"
              << "goal_id               : " << settings.goal_id << "\n"
              << "games played          : " << stats.games_played << "\n"
              << "  decisive games      : " << decisive << " ("
              << percent(decisive, stats.games_played) << ")\n"
              << "    won by 1st mover  : " << stats.wins_by_first_mover << "\n"
              << "    won by 2nd mover  : " << stats.wins_by_second_mover << "\n"
              << "  draws (no samples)  : " << stats.draws << " ("
              << percent(stats.draws, stats.games_played) << ")\n"
              << "samples written       : " << stats.samples_written << " / "
              << settings.num_samples << "\n"
              << "samples discarded     : " << stats.discarded_by_certainty
              << " (certainty <= certainty_threshold)\n"
              << "samples cut at the end: " << stats.truncated
              << " (dataset was already full)\n"
              << "time                  : " << format_number(std::round(seconds * 1000.0) / 1000.0)
              << " s\n"
              << "samples file          : " << settings.samples_file << "\n"
              << "schema file           : "
              << (settings.has_schema_file ? settings.schema_file
                                           : std::string("(skipped)"))
              << "\n";

    return cap_reached ? 2 : 0;
}

}  // namespace

// The entry point of the program. argc is the number of command-line words
// (including the program's own name) and argv holds those words. We expect
// exactly one extra word: the path of the input JSON file.
int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: " << (argc > 0 ? argv[0] : "haunt") << " <input.json>\n";
        return 1;
    }
    // Any error that nothing else caught ends up here, so the program prints a
    // readable message and exits with code 1 instead of crashing.
    try {
        return run(argv[1]);
    } catch (const std::exception& error) {
        std::cerr << "[error] unexpected failure: " << error.what() << "\n";
        return 1;
    }
}
