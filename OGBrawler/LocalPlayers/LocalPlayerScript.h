#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/LocalPlayerScript-rationale.md

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace brawlerLocalPlayerScript
{

enum class Op : std::uint8_t
{
    Join,
    Leave,
};

enum class Refusal : std::uint8_t
{
    None,
    EmptyToken,
    UnknownOp,
    NoTime,
    BadTime,
    TimeTooLarge,
    OutOfOrder,
    TooManySteps,
};

inline constexpr std::size_t   kMaxSteps          = 16u;
inline constexpr std::uint32_t kMaxMilliseconds   = 3'600'000u;
inline constexpr std::size_t   kMaxFractionDigits = 3u;
inline constexpr char          kStepSeparator     = ';';
inline constexpr char          kTimeSeparator     = '@';

struct Step
{
    Op            op             = Op::Join;
    std::uint32_t atMilliseconds = 0u;
};

struct Script
{
    std::array<Step, kMaxSteps> steps{};
    std::size_t count = 0u;

    Refusal     refusal        = Refusal::None;
    std::size_t badTokenIndex  = 0u;
    std::size_t badTokenOffset = 0u;
    std::size_t badTokenLength = 0u;

    constexpr bool accepted() const { return refusal == Refusal::None; }
    constexpr bool off() const { return accepted() && count == 0u; }
};

constexpr std::string_view opName(Op op)
{
    switch (op)
    {
    case Op::Join:  return "join";
    case Op::Leave: return "leave";
    }
    return "?";
}

constexpr std::string_view refusalName(Refusal refusal)
{
    switch (refusal)
    {
    case Refusal::None:         return "None";
    case Refusal::EmptyToken:   return "EmptyToken";
    case Refusal::UnknownOp:    return "UnknownOp";
    case Refusal::NoTime:       return "NoTime";
    case Refusal::BadTime:      return "BadTime";
    case Refusal::TimeTooLarge: return "TimeTooLarge";
    case Refusal::OutOfOrder:   return "OutOfOrder";
    case Refusal::TooManySteps: return "TooManySteps";
    }
    return "?";
}

namespace detail
{

template <typename CharT>
constexpr char32_t codePointOf(CharT unit)
{
    return static_cast<char32_t>(static_cast<std::make_unsigned_t<CharT>>(unit));
}

constexpr bool isBlank(char32_t codePoint)
{
    return codePoint == U' ' || codePoint == U'\t' || codePoint == U'\n' || codePoint == U'\r';
}

template <typename CharT>
constexpr bool equalsAscii(std::basic_string_view<CharT> text, std::string_view ascii)
{
    if (text.size() != ascii.size())
        return false;
    for (std::size_t i = 0u; i < text.size(); ++i)
    {
        if (codePointOf(text[i]) != static_cast<char32_t>(static_cast<unsigned char>(ascii[i])))
            return false;
    }
    return true;
}

struct ParsedTime
{
    Refusal       refusal        = Refusal::None;
    std::uint32_t atMilliseconds = 0u;
};

template <typename CharT>
constexpr ParsedTime parseMilliseconds(std::basic_string_view<CharT> text)
{
    if (text.empty())
        return ParsedTime{ Refusal::NoTime, 0u };

    std::uint64_t wholeSeconds   = 0u;
    std::size_t   wholeDigits    = 0u;
    std::size_t   i              = 0u;
    for (; i < text.size(); ++i)
    {
        const char32_t c = codePointOf(text[i]);
        if (c < U'0' || c > U'9')
            break;
        wholeSeconds = wholeSeconds * 10u + static_cast<std::uint64_t>(c - U'0');
        ++wholeDigits;
        if (wholeSeconds * 1000u > kMaxMilliseconds)
            return ParsedTime{ Refusal::TimeTooLarge, 0u };
    }
    if (wholeDigits == 0u)
        return ParsedTime{ Refusal::BadTime, 0u };

    std::uint64_t fraction       = 0u;
    std::size_t   fractionDigits = 0u;
    if (i < text.size())
    {
        if (codePointOf(text[i]) != U'.')
            return ParsedTime{ Refusal::BadTime, 0u };
        for (++i; i < text.size(); ++i)
        {
            const char32_t c = codePointOf(text[i]);
            if (c < U'0' || c > U'9' || fractionDigits == kMaxFractionDigits)
                return ParsedTime{ Refusal::BadTime, 0u };
            fraction = fraction * 10u + static_cast<std::uint64_t>(c - U'0');
            ++fractionDigits;
        }
        if (fractionDigits == 0u)
            return ParsedTime{ Refusal::BadTime, 0u };
    }
    for (std::size_t d = fractionDigits; d < kMaxFractionDigits; ++d)
        fraction *= 10u;

    const std::uint64_t total = wholeSeconds * 1000u + fraction;
    if (total > kMaxMilliseconds)
        return ParsedTime{ Refusal::TimeTooLarge, 0u };
    return ParsedTime{ Refusal::None, static_cast<std::uint32_t>(total) };
}

constexpr Script refused(Refusal refusal, std::size_t index, std::size_t offset, std::size_t length)
{
    Script script;
    script.refusal        = refusal;
    script.badTokenIndex  = index;
    script.badTokenOffset = offset;
    script.badTokenLength = length;
    return script;
}

} // namespace detail

template <typename CharT>
constexpr Script parse(std::basic_string_view<CharT> text)
{
    std::size_t first = 0u;
    std::size_t last  = text.size();
    while (first < last && detail::isBlank(detail::codePointOf(text[first])))
        ++first;
    while (last > first && detail::isBlank(detail::codePointOf(text[last - 1u])))
        --last;

    Script script;
    if (first == last)
        return script;

    std::size_t tokenIndex = 0u;
    std::size_t begin      = first;
    while (true)
    {
        std::size_t end = begin;
        while (end < last && detail::codePointOf(text[end]) != static_cast<char32_t>(kStepSeparator))
            ++end;

        std::size_t tokenBegin = begin;
        std::size_t tokenEnd   = end;
        while (tokenBegin < tokenEnd && detail::isBlank(detail::codePointOf(text[tokenBegin])))
            ++tokenBegin;
        while (tokenEnd > tokenBegin && detail::isBlank(detail::codePointOf(text[tokenEnd - 1u])))
            --tokenEnd;
        const std::basic_string_view<CharT> token = text.substr(tokenBegin, tokenEnd - tokenBegin);

        if (token.empty())
            return detail::refused(Refusal::EmptyToken, tokenIndex, tokenBegin, 0u);
        if (script.count == kMaxSteps)
            return detail::refused(Refusal::TooManySteps, tokenIndex, tokenBegin, token.size());

        std::size_t at = 0u;
        while (at < token.size() && detail::codePointOf(token[at]) != static_cast<char32_t>(kTimeSeparator))
            ++at;

        const std::basic_string_view<CharT> opText = token.substr(0u, at);
        Step step;
        if (detail::equalsAscii(opText, opName(Op::Join)))
            step.op = Op::Join;
        else if (detail::equalsAscii(opText, opName(Op::Leave)))
            step.op = Op::Leave;
        else
            return detail::refused(Refusal::UnknownOp, tokenIndex, tokenBegin, token.size());

        if (at == token.size())
            return detail::refused(Refusal::NoTime, tokenIndex, tokenBegin, token.size());

        const detail::ParsedTime time = detail::parseMilliseconds(token.substr(at + 1u));
        if (time.refusal != Refusal::None)
            return detail::refused(time.refusal, tokenIndex, tokenBegin, token.size());
        step.atMilliseconds = time.atMilliseconds;

        if (script.count > 0u && step.atMilliseconds < script.steps[script.count - 1u].atMilliseconds)
            return detail::refused(Refusal::OutOfOrder, tokenIndex, tokenBegin, token.size());

        script.steps[script.count] = step;
        ++script.count;

        if (end == last)
            break;
        begin = end + 1u;
        ++tokenIndex;
    }
    return script;
}

constexpr Script parse(std::string_view text)
{
    return parse<char>(text);
}

constexpr const Step* dueStep(const Script& script, std::size_t nextStep, std::uint32_t elapsedMilliseconds)
{
    if (!script.accepted() || nextStep >= script.count)
        return nullptr;
    const Step& step = script.steps[nextStep];
    return step.atMilliseconds <= elapsedMilliseconds ? &step : nullptr;
}

static_assert(parse("").off() && parse("  ").off(), "LocalPlayerScript: an empty or blank script is off");
static_assert(parse("join@10;join@15;leave@30").count == 3u
                  && parse("join@10;join@15;leave@30").steps[2].op == Op::Leave
                  && parse("join@10;join@15;leave@30").steps[2].atMilliseconds == 30'000u,
              "LocalPlayerScript: the backlog's example script parses to three steps");
static_assert(parse("join@2.5").steps[0].atMilliseconds == 2'500u && parse("join@0.125").steps[0].atMilliseconds == 125u,
              "LocalPlayerScript: seconds take up to three fraction digits");
static_assert(parse("join@10;jion@15").refusal == Refusal::UnknownOp && parse("join@10;jion@15").badTokenIndex == 1u
                  && parse("join@10;jion@15").badTokenOffset == 8u && parse("join@10;jion@15").badTokenLength == 7u,
              "LocalPlayerScript: a refusal names the bad token's index, offset and length");

} // namespace brawlerLocalPlayerScript
