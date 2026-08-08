#pragma once

#include <cstdint>

// ESP32-C3 Super Mini -- pinagem PADRAO (sem PCB especifica, ajuste
// pra sua fiacao real).
//
// Assume ligacao "direta": GPIO20 <-> TX do GPS, GPIO21 <-> RX do
// GPS. Pins::GPS::RX / Pins::GPS::TX sao os pinos DO ESP32 -- veja o
// comentario em esp32s3_default.h sobre por que isso importa e como
// confirmar fisicamente antes de confiar nesses valores.
namespace Pins { namespace GPS
{
    inline constexpr uint8_t RX = 20; // pino do ESP que RECEBE -- precisa ligar ao TX do GPS
    inline constexpr uint8_t TX = 21; // pino do ESP que TRANSMITE -- precisa ligar ao RX do GPS
}}
