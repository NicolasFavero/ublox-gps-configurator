#pragma once

#include <cstdint>

// ESP32-S3 -- PCB do aeromodelo autonomo.
//
// Ligacao fisica CONFIRMADA na placa:
//   GPIO43 <-> RX do modulo GPS
//   GPIO13 <-> TX do modulo GPS
//
// Pins::GPS::RX / Pins::GPS::TX abaixo sao os pinos DO ESP32 (nao do
// GPS) -- e o que HardwareSerial::begin(baud, config, rxPin, txPin)
// espera. Por isso os valores parecem "invertidos" em relacao a
// tabela acima: o rxPin do ESP e o que fica ligado ao TX do GPS, e
// vice-versa.
namespace Pins { namespace GPS
{
    inline constexpr uint8_t RX = 13; // pino do ESP que RECEBE -- ligado ao TX do GPS
    inline constexpr uint8_t TX = 43; // pino do ESP que TRANSMITE -- ligado ao RX do GPS
}}
