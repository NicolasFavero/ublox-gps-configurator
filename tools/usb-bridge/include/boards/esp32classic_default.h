#pragma once

#include <cstdint>

// ESP32 clássico (DevKitC, WROOM-32 etc.) -- sem USB nativo, mas o
// bridge funciona igual: "Serial" aqui vira a UART0 exposta pelo
// chip USB-serial da própria placa (CP2102/CH340), e a GPS fala com
// uma segunda UART (UART2) em pinos GPIO comuns.
//
// Assume ligação "direta": GPIO16 <-> TX do GPS, GPIO17 <-> RX do
// GPS -- ajuste pra sua fiação real. Ver comentário em
// esp32s3_default.h sobre por que isso importa e como confirmar
// fisicamente antes de confiar nesses valores.
namespace Pins { namespace GPS
{
    inline constexpr uint8_t RX = 16; // pino do ESP que RECEBE -- precisa ligar ao TX do GPS
    inline constexpr uint8_t TX = 17; // pino do ESP que TRANSMITE -- precisa ligar ao RX do GPS
}}
