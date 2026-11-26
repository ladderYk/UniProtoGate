// src/Transport/include/MyProt/Transport/StreamFraming.hpp
// Stream framing helpers shared by byte-stream channels (TCP / TLS).
//
// Both channels collect bytes from the transport and need the same answer to two
// questions: "is a complete response frame available?" and "what is the hard cap
// for one frame?". Keeping the rules here means TLS behaves exactly like TCP and a
// future channel cannot drift from the framing semantics (ADR-0021 / ADR-0024).

#pragma once
#include <cstddef>

#include "MyProt/Core/Config.hpp"
#include "MyProt/Transport/LengthFieldFrameParser.hpp"

namespace MyProt { namespace Transport {

/// True when the receive buffer already holds one complete frame.
/// LengthField semantics match v1: total = len + adjustment (lengthIncludesHeader)
/// or headerLength + len + adjustment otherwise.
inline bool StreamFrameComplete(const Core::Bytes& bytes,
                                const Core::FramingConfig& framing) {
    switch (framing.type) {
    case Core::FramingType::Fixed:
        return bytes.size() >= static_cast<std::size_t>(framing.fixed.fixedLength);

    case Core::FramingType::LengthField: {
        // Shared length-field semantics with the simulator / inbound transports
        // (fixed or varint, ADR-0021). An invalid spec is reported by the parser
        // layer; do not block here.
        const LengthFieldFrameParser::FrameLayout layout =
            LengthFieldFrameParser::Measure(framing.lengthField,
                                            bytes.data(), bytes.size());
        return !layout.needMore;
    }

    case Core::FramingType::Silence:
        // TCP is a byte stream with no character-gap concept: degrade to
        // "the first received block is the complete response".
        return true;

    case Core::FramingType::Message:
        return true;   // CAN reserved (ADR-0002); a stream channel should not get here
    }
    return true;
}

/// Hard cap for the active framing branch (guards against oversized frames).
inline std::size_t StreamMaxFrameSize(const Core::FramingConfig& framing) {
    switch (framing.type) {
    case Core::FramingType::Fixed:
        return static_cast<std::size_t>(framing.fixed.fixedLength);
    case Core::FramingType::Silence:
        return static_cast<std::size_t>(framing.silence.maxFrameSize);
    default:
        return static_cast<std::size_t>(framing.lengthField.maxFrameSize);
    }
}

}} // namespace MyProt::Transport
