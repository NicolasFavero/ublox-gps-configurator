#pragma once

#include <cstdint>

// ESP32-S3 Super Mini -- pinagem PADRAO (sem PCB especifica, ajuste
// pra sua fiacao real -- ver esp32s3_customPins.h como exemplo de
// arquivo com fiacao confirmada em PCB).
//
// Assume ligacao "direta": GPIO43 <-> TX do GPS, GPIO44 <-> RX do
// GPS. Pins::GPS::RX / Pins::GPS::TX sao os pinos DO ESP32 (o que
// HardwareSerial::begin(baud, config, rxPin, txPin) espera) --
// CONFIRME fisicamente antes de confiar nesses valores; foi
// justamente uma suposicao errada aqui que quebrou a versao
// anterior deste projeto.
namespace Pins { namespace GPS
{
    inline constexpr uint8_t RX = 44; // pino do ESP que RECEBE -- precisa ligar ao TX do GPS
    inline constexpr uint8_t TX = 43; // pino do ESP que TRANSMITE -- precisa ligar ao RX do GPS
}}
