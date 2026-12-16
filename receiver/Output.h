#pragma once

#include "Message.h"

#include <cstdio>

namespace ikp {

// Upisuje jednu binarnu poruku u prvi slobodan numerisani fajl u direktorijumu.
bool saveFile(const wchar_t* directory, unsigned& number, const Message& message);

// Ispisuje sve bajtove poruke i novi red, uključujući prazne poruke.
bool printMessage(std::FILE* output, const Message& message);

} // namespace ikp
