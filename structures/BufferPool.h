#pragma once

namespace ikp {

// Jedna protokolska nit upravlja svojim pool-om preko indeksa blokova.
class BufferPool {
public:
    static constexpr int capacity = 64;
    static constexpr int blockBytes = 1400;
    static constexpr int empty = -1;

    // Povezuje sve blokove u slobodnu listu.
    BufferPool();
    BufferPool(const BufferPool&) = delete;
    BufferPool& operator=(const BufferPool&) = delete;

    // Skida prvi slobodan blok ili vraca empty kada je pool pun.
    int acquire();
    // Vraca adresu zauzetog bloka. Vazi samo do release().
    unsigned char* data(int index);
    // Vraca blok na pocetak liste. Odbija nepoznat ili vec vracen blok.
    bool release(int index);

private:
    static constexpr int inUse = -2;
    unsigned char blocks[capacity][blockBytes];
    int next[capacity];
    int first = 0;
};

} // namespace ikp
