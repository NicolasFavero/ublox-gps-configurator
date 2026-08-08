#pragma once

// Despachante -- so escolhe qual arquivo de pinos incluir, baseado
// na macro de ambiente definida em platformio.ini (-D BOARD_...).
// Os valores de fato ficam em include/boards/, um arquivo por placa
// -- assim cada PCB tem sua fiacao documentada isoladamente, sem
// #ifdef misturado com os valores.

#if defined(BOARD_ESP32S3_DEFAULT)
    #include "boards/esp32s3_default.h"

#elif defined(BOARD_ESP32C3_DEFAULT)
    #include "boards/esp32c3_default.h"

#elif defined(BOARD_ESP32CLASSIC_DEFAULT)
    #include "boards/esp32classic_default.h"

#elif defined(BOARD_ESP32S3_CUSTOM)
    #include "boards/esp32s3_customPins.h"

#else
    #error "Defina o ambiente de placa em build_flags: BOARD_ESP32S3_DEFAULT, BOARD_ESP32C3_DEFAULT, BOARD_ESP32CLASSIC_DEFAULT ou BOARD_ESP32S3_CUSTOM"
#endif
