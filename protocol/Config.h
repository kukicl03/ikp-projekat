#pragma once

namespace ikp {

// Pocetne vrednosti za lokalne provere. Velicinu prozora tek treba izmeriti.
struct Config {
    int segmentBytes = 1024;
    int windowSize = 8;
    int ackTimeoutMs = 250;
    int maxAttempts = 8;
    int transferTimeoutMs = 120000;

    // Proverava ogranicenja jednog pool-a i rokova pre otvaranja soketa.
    bool valid() const;
};

} // namespace ikp
