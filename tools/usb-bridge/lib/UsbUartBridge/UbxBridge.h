#pragma once

#include <Arduino.h>

// Ponte transparente USB <-> UART pra configurar um receptor u-blox
// ja soldado na PCB usando a interface web deste repositorio
// (../../index.html).
//
// O ESP32 NAO interpreta o protocolo UBX de verdade -- so espelha
// bytes nos dois sentidos e observa pacotes CFG-PRT passando pra
// descobrir quando o GPS vai mudar de baudrate, acompanhando essa
// troca automaticamente do lado da UART fisica.
class UbxBridge
{
public:

    // rxPin/txPin: pinos da UART fisica ligada ao GPS (nao confundir
    // com a USB nativa, que e outro periferico e nao passa por aqui).
    UbxBridge(HardwareSerial& gpsSerial, uint8_t rxPin, uint8_t txPin);

    // Testa os baudrates mais comuns ate achar em qual o GPS
    // responde, e ja deixa a UART aberta nesse baud. Chamar uma vez
    // no setup(). Imprime o progresso no Serial (USB) -- nesse
    // momento ainda nao ha risco de poluir o canal binario da ponte,
    // porque o navegador so comeca a mandar bytes depois que a
    // ponte estiver de pe.
    uint32_t autoDetect();

    // Repassa bytes nos dois sentidos (USB<->GPS) e cuida da troca
    // de baudrate automaticamente quando reconhece um CFG-PRT valido
    // passando pela ponte. Chamar a cada loop().
    void pump();

    uint32_t currentBaud() const { return gpsBaud; }

private:

    static constexpr uint16_t MAX_PACKET = 128;
    static constexpr uint32_t BAUD_CHANGE_SETTLE_MS = 10;

    HardwareSerial& gps;
    uint8_t rxPin;
    uint8_t txPin;

    uint32_t gpsBaud = 115200;

    bool pendingBaudChange = false;
    uint32_t pendingNewBaud = 0;
    uint32_t baudChangeTime = 0;

    struct
    {
        uint8_t data[MAX_PACKET];
        uint16_t index = 0;
        uint16_t expected = 0;
        bool receiving = false;
    } ubx;

    void clearGps();
    void setGpsBaud(uint32_t baud);
    bool testBaud(uint32_t baud);

    // Maquina de estados que SO observa os bytes que passam (nunca
    // os altera) pra detectar um CFG-PRT valido e extrair o novo
    // baudrate pedido. Nao valida o campo de length contra um valor
    // fixo -- esse campo varia por firmware/numero de linhas de
    // extensao do MON-VER, entao travar num tamanho especifico
    // quebraria a deteccao em receptores diferentes.
    void inspectUbx(uint8_t b);
};
