#pragma once

// Isto é um EXEMPLO ilustrativo do formato que o botão "Exportar para
// C++" da interface web (../../index.html) gera -- não é a
// configuração do seu GPS. Gere o arquivo de verdade conectando seu
// módulo real, rodando o Diagnóstico, e clicando em "Exportar".
//
// Só tem 2 comandos aqui (measurement rate + dynamic model/fix mode)
// porque esses não dependem de ler nada do hardware antes -- dá pra
// gerar um exemplo válido sem ter um GPS real conectado. Baudrate e
// GNSS, na exportação de verdade, partem de uma leitura prévia do
// seu módulo (pra não zerar outros campos da porta / apagar outras
// constelações sem querer) -- não dá pra fabricar um exemplo
// hipotético seguro pra esses dois sem um dispositivo real por trás.
//
// Requer "Command" já declarado -- inclua ApplyGpsConfig.h antes
// deste arquivo (ver example/main.cpp).

// Measurement Rate -> 200ms (5Hz)
inline constexpr uint8_t CMD_00_MEASUREMENT_RATE[] = {0xB5,0x62,0x06,0x08,0x06,0x00,0xC8,0x00,0x01,0x00,0x01,0x00,0xDE,0x6A};

// CFG-NAV5 dynamicModel=Airborne 1g (6), fixMode=3D only (2)
inline constexpr uint8_t CMD_01_CFG_NAV5_DYNAMICMODEL_AIRBORNE_1G_FIXMODE_3D_ONLY[] = {0xB5,0x62,0x06,0x24,0x24,0x00,0x05,0x00,0x06,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x5B,0x86};

inline constexpr Command Commands[] = {
    { "Measurement Rate -> 200ms", CMD_00_MEASUREMENT_RATE, sizeof(CMD_00_MEASUREMENT_RATE), false, 0u },
    { "CFG-NAV5 dynamicModel=Airborne 1g, fixMode=3D only", CMD_01_CFG_NAV5_DYNAMICMODEL_AIRBORNE_1G_FIXMODE_3D_ONLY, sizeof(CMD_01_CFG_NAV5_DYNAMICMODEL_AIRBORNE_1G_FIXMODE_3D_ONLY), false, 0u },
};

constexpr size_t COMMAND_COUNT = sizeof(Commands) / sizeof(Commands[0]);
