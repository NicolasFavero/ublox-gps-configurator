#include "UbxBridge.h"

namespace
{
    constexpr uint32_t BAUD_TABLE[] = {115200, 57600, 38400, 19200, 9600};

    constexpr uint8_t MON_VER[] = {0xB5,0x62, 0x0A,0x04, 0x00,0x00, 0x0E,0x34};

    // Sentenca PUBX,CONFIG -- reabilita UBX (bit1) como protocolo de
    // entrada/saida na porta 1 (UART), mantendo NMEA (bit0) tambem
    // ativo. E' o mecanismo OFICIAL da u-blox pra "resgatar" uma
    // porta que ficou presa em NMEA-only e por isso ignora qualquer
    // comando UBX binario (caso deste GPS) -- e' processada mesmo
    // com a porta so aceitando NMEA no momento, exatamente pra cobrir
    // esse cenario. Baud aqui e' so o valor reportado no campo, nao
    // muda o baud atual da porta.
    void sendUbxUnlock(HardwareSerial& gps, uint32_t baud)
    {
        char msg[48];
        int n = snprintf(msg, sizeof(msg), "PUBX,41,1,0007,0007,%lu,0", (unsigned long)baud);

        uint8_t cs = 0;
        for (int i = 0; i < n; i++)
            cs ^= (uint8_t)msg[i];

        gps.printf("$%s*%02X\r\n", msg, cs);
        gps.flush();
    }
}

UbxBridge::UbxBridge(HardwareSerial& gpsSerial, uint8_t rxPin, uint8_t txPin)
    : gps(gpsSerial), rxPin(rxPin), txPin(txPin)
{
}

void UbxBridge::clearGps()
{
    while (gps.available() > 0)
        gps.read();
}

void UbxBridge::setGpsBaud(uint32_t baud)
{
    gps.flush();
    gps.end();
    gps.begin(baud, SERIAL_8N1, rxPin, txPin);

    gpsBaud = baud;

    // Nao imprime debug aqui: Serial (USB nativo) e o MESMO canal
    // usado pra ponte binaria UBX com a pagina web. Qualquer texto
    // ASCII injetado aqui no meio do fluxo binario -- bem na hora em
    // que o baud muda -- quebra o parser da pagina logo depois de
    // qualquer troca de baudrate.
}

bool UbxBridge::testBaud(uint32_t baud)
{
    gps.end();
    gps.begin(baud, SERIAL_8N1, rxPin, txPin);

    clearGps();

    sendUbxUnlock(gps, baud);
    delay(50); // da tempo do modulo aplicar a mudanca de mascara antes do poll

    clearGps();

    gps.write(MON_VER, sizeof(MON_VER));
    gps.flush();

    delay(20); // alguns receptores demoram alguns ms pra responder

    uint32_t t0 = millis();
    uint8_t state = 0;

    while (millis() - t0 < 500)
    {
        yield(); // cede CPU pras tasks de sistema (USB CDC inclusive)
                 // enquanto espera resposta do GPS -- sem isso esse
                 // loop gira sem ceder nada por ate 500ms, 5x seguidas.

        while (gps.available())
        {
            uint8_t b = gps.read();

            switch (state)
            {
                case 0: state = (b == 0xB5) ? 1 : 0; break;
                case 1: state = (b == 0x62) ? 2 : 0; break;
                case 2: state = (b == 0x0A) ? 3 : 0; break;

                case 3:
                    // Classe+ID batendo com a resposta de MON-VER ja
                    // e confirmacao suficiente do baud -- nao
                    // depende do tamanho do payload.
                    if (b == 0x04)
                    {
                        clearGps();
                        return true;
                    }
                    state = 0;
                    break;
            }
        }
    }

    clearGps();
    return false;
}

uint32_t UbxBridge::autoDetect()
{
    Serial.println();
    Serial.println("Searching GPS...");

    for (auto baud : BAUD_TABLE)
    {
        Serial.printf("Trying %lu...\n", baud);

        if (testBaud(baud))
        {
            Serial.printf("GPS found at %lu\n", baud);
            gpsBaud = baud;
            return baud;
        }
    }

    Serial.println("GPS not found.");

    gpsBaud = BAUD_TABLE[0];
    gps.begin(gpsBaud, SERIAL_8N1, rxPin, txPin);

    return gpsBaud;
}

void UbxBridge::inspectUbx(uint8_t b)
{
    // Protecao contra overflow
    if (ubx.index >= MAX_PACKET)
    {
        ubx.index = 0;
        ubx.expected = 0;
        ubx.receiving = false;
        return;
    }

    // Procura sincronismo (0xB5 0x62)
    if (!ubx.receiving)
    {
        switch (ubx.index)
        {
            case 0:
                if (b == 0xB5) { ubx.data[0] = b; ubx.index = 1; }
                return;

            case 1:
                if (b == 0x62) { ubx.data[1] = b; ubx.index = 2; }
                else ubx.index = 0;
                return;

            default:
                ubx.data[ubx.index++] = b;

                if (ubx.index == 6) // cabecalho completo
                {
                    uint16_t len = (uint16_t)ubx.data[4] | ((uint16_t)ubx.data[5] << 8);

                    if (len > MAX_PACKET - 8) // pacote maior que o buffer
                    {
                        ubx.index = 0;
                        ubx.expected = 0;
                        ubx.receiving = false;
                        return;
                    }

                    ubx.expected = len + 8;
                    ubx.receiving = true;
                }
                return;
        }
    }

    // Recebendo o restante do pacote
    ubx.data[ubx.index++] = b;

    if (ubx.index < ubx.expected)
        return;

    // Validacao do checksum UBX
    uint8_t ckA = 0, ckB = 0;

    for (uint16_t i = 2; i < ubx.expected - 2; i++)
    {
        ckA += ubx.data[i];
        ckB += ckA;
    }

    if (ckA == ubx.data[ubx.expected - 2] && ckB == ubx.data[ubx.expected - 1])
    {
        // Detecta somente CFG-PRT
        if (ubx.data[2] == 0x06 && ubx.data[3] == 0x00 && ubx.expected >= 28)
        {
            uint32_t baud =
                (uint32_t)ubx.data[14] |
                ((uint32_t)ubx.data[15] << 8) |
                ((uint32_t)ubx.data[16] << 16) |
                ((uint32_t)ubx.data[17] << 24);

            if (baud != 0 && baud != gpsBaud)
            {
                pendingNewBaud = baud;
                pendingBaudChange = true;
                // Sem print aqui pelo mesmo motivo de setGpsBaud().
            }
        }
        // Idem sem print no caminho de checksum invalido -- mesmo
        // canal binario da ponte.
    }

    ubx.index = 0;
    ubx.expected = 0;
    ubx.receiving = false;
}

void UbxBridge::pump()
{
    static uint8_t usbBuffer[512];
    static uint8_t gpsBuffer[512];

    // USB -> GPS
    while (Serial.available() > 0)
    {
        int n = Serial.readBytes(usbBuffer, min((int)sizeof(usbBuffer), Serial.available()));

        // So observa os bytes pra detectar um possivel CFG-PRT --
        // todos os bytes continuam sendo enviados ao GPS de qualquer
        // forma.
        for (int i = 0; i < n; i++)
            inspectUbx(usbBuffer[i]);

        gps.write(usbBuffer, n);

        if (pendingBaudChange)
            baudChangeTime = millis();
    }

    // Aguarda o GPS aplicar o novo baudrate antes de acompanhar
    if (pendingBaudChange && millis() - baudChangeTime >= BAUD_CHANGE_SETTLE_MS)
    {
        pendingBaudChange = false;
        setGpsBaud(pendingNewBaud);
    }

    // GPS -> USB
    while (gps.available() > 0)
    {
        int n = gps.readBytes(gpsBuffer, min((int)sizeof(gpsBuffer), gps.available()));
        Serial.write(gpsBuffer, n);
    }
}
