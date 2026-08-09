#pragma once

// Isto é um EXEMPLO ilustrativo do formato que o botão "Exportar para
// C++" da interface web (../../../index.html) gera -- não é a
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
// deste arquivo (ver examples/basic/src/main.cpp).

//EXEMPLO DE CONFIGURAÇÃO EXPORTADA DO INDEX.HTML: 

//------------------------------------------------------------------------------------

// ---- COLE O BLOCO ABAIXO EM gpsSettings.h ----
// Gerado pela interface web (Web Serial) a partir do estado atual
// do GPS (nao so do que foi mexido nesta sessao) -- forca TODA a
// configuracao relevante, entao funciona mesmo se o GPS perder a
// config salva (bateria/BBR descarregada) e voltar de fabrica:
// reenviar esses comandos no setup() recoloca tudo certo.
// 4 comando(s).

// Baudrate -> 115200
inline constexpr uint8_t CMD_00_BAUDRATE____115200[] = {181,98,6,0,20,0,1,0,0,0,192,8,0,0,0,194,1,0,7,0,7,0,0,0,0,0,180,150};

// CFG-RATE measurementRate=140ms
inline constexpr uint8_t CMD_01_CFG_RATE_MEASUREMENTRATE_140MS[] = {181,98,6,8,6,0,140,0,1,0,1,0,162,2};

// CFG-NAV5 dynamicModel=Airborne2g, fixMode=3Donly
inline constexpr uint8_t CMD_02_CFG_NAV5_DYNAMICMODEL_AIRBORNE2G__FIXMODE_3DONLY[] = {181,98,6,36,36,0,5,0,7,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,92,168};

// CFG-GNSS (ligadas: GPS+SBAS)
inline constexpr uint8_t CMD_03_CFG_GNSS__LIGADAS__GPS_SBAS_[] = {181,98,6,62,36,0,0,22,22,4,0,4,255,0,1,0,0,0,1,1,3,0,1,0,0,0,5,0,3,0,0,0,0,0,6,8,255,0,0,0,0,0,183,7};

inline constexpr Command Commands[] = {
    { "Baudrate -> 115200", CMD_00_BAUDRATE____115200, sizeof(CMD_00_BAUDRATE____115200), true, 115200u },
    { "CFG-RATE measurementRate=140ms", CMD_01_CFG_RATE_MEASUREMENTRATE_140MS, sizeof(CMD_01_CFG_RATE_MEASUREMENTRATE_140MS), false, 0u },
    { "CFG-NAV5 dynamicModel=Airborne2g, fixMode=3Donly", CMD_02_CFG_NAV5_DYNAMICMODEL_AIRBORNE2G__FIXMODE_3DONLY, sizeof(CMD_02_CFG_NAV5_DYNAMICMODEL_AIRBORNE2G__FIXMODE_3DONLY), false, 0u },
    { "CFG-GNSS (ligadas: GPS+SBAS)", CMD_03_CFG_GNSS__LIGADAS__GPS_SBAS_, sizeof(CMD_03_CFG_GNSS__LIGADAS__GPS_SBAS_), false, 0u },
};

constexpr size_t COMMAND_COUNT = sizeof(Commands)/sizeof(Commands[0]);
// ---- FIM DO BLOCO ----