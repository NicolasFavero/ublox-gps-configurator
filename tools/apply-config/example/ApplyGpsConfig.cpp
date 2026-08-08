#include "ApplyGpsConfig.h"

#include <string.h>
#include <stdio.h>

namespace
{
    struct UbxResponse
    {
        uint8_t cls = 0;
        uint8_t id = 0;
        uint16_t length = 0;
        uint8_t payload[256];
        bool validChecksum = false;
        bool received = false;
    };

    void checksumStep(uint8_t b, uint8_t& ckA, uint8_t& ckB)
    {
        ckA = (uint8_t)(ckA + b);
        ckB = (uint8_t)(ckB + ckA);
    }

    bool readByte(HardwareSerial& s, uint8_t& b, uint32_t timeoutMs)
    {
        uint32_t start = millis();
        while(millis() - start < timeoutMs)
        {
            if(s.available())
            {
                b = (uint8_t)s.read();
                return true;
            }
        }
        return false;
    }

    // Le um pacote UBX inteiro (frame B5 62 ... checksum) da porta,
    // com timeout total 'timeoutMs' contado por byte (igual ao resto
    // do ecossistema -- ver UBX.cpp na pasta do bridge).
    bool readUbxResponse(HardwareSerial& s, UbxResponse& resp, uint32_t timeoutMs)
    {
        resp.received = false;
        resp.validChecksum = false;

        uint8_t b;
        while(true)
        {
            if(!readByte(s, b, timeoutMs)) return false;
            if(b != 0xB5) continue;

            if(!readByte(s, b, timeoutMs)) return false;
            if(b != 0x62) continue;

            break;
        }

        readByte(s, resp.cls, timeoutMs);
        readByte(s, resp.id, timeoutMs);

        uint8_t l1 = 0, l2 = 0;
        readByte(s, l1, timeoutMs);
        readByte(s, l2, timeoutMs);
        resp.length = (uint16_t)(l1 | (l2 << 8));

        if(resp.length > sizeof(resp.payload))
            return false; // pacote maior do que sabemos guardar -- descarta

        for(uint16_t i = 0; i < resp.length; i++)
        {
            if(!readByte(s, resp.payload[i], timeoutMs))
                return false;
        }

        uint8_t ckA = 0, ckB = 0;
        if(!readByte(s, ckA, timeoutMs)) return false;
        if(!readByte(s, ckB, timeoutMs)) return false;

        uint8_t calcA = 0, calcB = 0;
        checksumStep(resp.cls, calcA, calcB);
        checksumStep(resp.id, calcA, calcB);
        checksumStep(l1, calcA, calcB);
        checksumStep(l2, calcA, calcB);
        for(uint16_t i = 0; i < resp.length; i++)
            checksumStep(resp.payload[i], calcA, calcB);

        resp.validChecksum = (ckA == calcA) && (ckB == calcB);
        resp.received = true;

        return true;
    }

    bool isAck(const UbxResponse& r)
    {
        return r.received && r.validChecksum && r.cls == 0x05 && r.id == 0x01;
    }

    void sendPacket(HardwareSerial& s, const uint8_t* packet, size_t length)
    {
        while(s.available()) s.read(); // drena lixo acumulado antes de mandar
        s.write(packet, length);
        s.flush();
    }

    // Espacamento extra entre comandos, alem da espera por ACK -- ver
    // motivo no comentario de applyGpsConfig() no .h. So importa em
    // baud baixo; em 57600+ fica em 0 (o proprio tempo de transmissao
    // + espera de ACK ja e folga suficiente).
    uint32_t interCommandDelayMs(uint32_t baud)
    {
        if(baud >= 57600) return 0;
        if(baud >= 19200) return 30;
        return 80; // 9600 ou menos
    }

    uint32_t u4(const uint8_t* p)
    {
        return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    }

    uint16_t u2(const uint8_t* p)
    {
        return (uint16_t)(p[0] | (p[1] << 8));
    }

    void appendStr(char* buf, size_t bufSize, size_t& pos, const char* text)
    {
        if(bufSize == 0 || pos >= bufSize - 1)
            return;

        size_t len = strlen(text);
        size_t room = bufSize - pos - 1; // -1 reserva espaco pro '\0'
        size_t toCopy = (len < room) ? len : room;

        memcpy(buf + pos, text, toCopy);
        pos += toCopy;
        buf[pos] = '\0';
    }

    const char* gnssName(uint8_t id)
    {
        switch(id)
        {
            case 0: return "gps";
            case 1: return "sbas";
            case 2: return "galileo";
            case 3: return "beidou";
            case 4: return "imes";
            case 5: return "qzss";
            case 6: return "glonass";
            default: return "unknown";
        }
    }

    // Comandos de poll (payload vazio) -- mesmos valores documentados
    // e conferidos em tools/usb-bridge e no index.html.
    const uint8_t POLL_CFG_PRT[]  = {0xB5,0x62,0x06,0x00,0x00,0x00,0x06,0x18};
    const uint8_t POLL_CFG_RATE[] = {0xB5,0x62,0x06,0x08,0x00,0x00,0x0E,0x30};
    const uint8_t POLL_CFG_NAV5[] = {0xB5,0x62,0x06,0x24,0x00,0x00,0x2A,0x84};
    const uint8_t POLL_CFG_GNSS[] = {0xB5,0x62,0x06,0x3E,0x00,0x00,0x44,0xD2};
}

size_t applyGpsConfig(
    HardwareSerial& gpsSerial,
    const Command* commands,
    size_t count,
    uint32_t initialBaud)
{
    size_t okCount = 0;
    uint32_t currentBaud = initialBaud;

    for(size_t i = 0; i < count; i++)
    {
        const Command& cmd = commands[i];

        sendPacket(gpsSerial, cmd.packet, cmd.length);

        if(cmd.isBaudrateChange)
        {
            // O receptor pode passar a falar no baud novo antes de
            // qualquer resposta chegar -- nao da pra confiar num ACK
            // sincrono aqui (mesma logica usada na interface web e
            // no bridge). Espera um instante, troca a UART local pro
            // baud novo, espera de novo, e conta como aplicado.
            delay(200);
            gpsSerial.updateBaudRate(cmd.newBaud);
            currentBaud = cmd.newBaud;
            delay(200);

            okCount++;
            continue;
        }

        UbxResponse resp;
        if(readUbxResponse(gpsSerial, resp, 1000) && isAck(resp))
            okCount++;

        delay(interCommandDelayMs(currentBaud));
    }

    return okCount;
}

size_t readGpsConfigJson(
    HardwareSerial& gpsSerial,
    char* outBuffer,
    size_t outBufferSize)
{
    if(outBuffer == nullptr || outBufferSize == 0)
        return 0;

    size_t pos = 0;
    char tmp[48];

    appendStr(outBuffer, outBufferSize, pos, "{");

    // CFG-PRT -> baud
    {
        sendPacket(gpsSerial, POLL_CFG_PRT, sizeof(POLL_CFG_PRT));

        UbxResponse r;
        if(readUbxResponse(gpsSerial, r, 1000) && r.validChecksum && r.length >= 20)
        {
            snprintf(tmp, sizeof(tmp), "\"baud\":%lu,", (unsigned long)u4(r.payload + 8));
            appendStr(outBuffer, outBufferSize, pos, tmp);
        }
        else
        {
            appendStr(outBuffer, outBufferSize, pos, "\"baud\":null,");
        }
    }

    // CFG-RATE -> rateMs
    {
        sendPacket(gpsSerial, POLL_CFG_RATE, sizeof(POLL_CFG_RATE));

        UbxResponse r;
        if(readUbxResponse(gpsSerial, r, 1000) && r.validChecksum && r.length >= 6)
        {
            snprintf(tmp, sizeof(tmp), "\"rateMs\":%u,", u2(r.payload));
            appendStr(outBuffer, outBufferSize, pos, tmp);
        }
        else
        {
            appendStr(outBuffer, outBufferSize, pos, "\"rateMs\":null,");
        }
    }

    // CFG-NAV5 -> dynModel, fixMode (numeros crus -- mesmos codigos
    // documentados no README principal / index.html)
    {
        sendPacket(gpsSerial, POLL_CFG_NAV5, sizeof(POLL_CFG_NAV5));

        UbxResponse r;
        if(readUbxResponse(gpsSerial, r, 1000) && r.validChecksum && r.length >= 36)
        {
            snprintf(tmp, sizeof(tmp), "\"dynModel\":%u,\"fixMode\":%u,", r.payload[2], r.payload[3]);
            appendStr(outBuffer, outBufferSize, pos, tmp);
        }
        else
        {
            appendStr(outBuffer, outBufferSize, pos, "\"dynModel\":null,\"fixMode\":null,");
        }
    }

    // CFG-GNSS -> gnss:{...}
    {
        sendPacket(gpsSerial, POLL_CFG_GNSS, sizeof(POLL_CFG_GNSS));

        appendStr(outBuffer, outBufferSize, pos, "\"gnss\":{");

        UbxResponse r;
        if(readUbxResponse(gpsSerial, r, 1000) && r.validChecksum && r.length >= 4)
        {
            uint8_t blocks = r.payload[3];
            bool first = true;

            for(uint8_t i = 0; i < blocks; i++)
            {
                uint16_t p = 4 + (uint16_t)i * 8;
                if(p + 8 > r.length) break;

                uint8_t id = r.payload[p];
                uint32_t flags = u4(r.payload + p + 4);

                if(!first) appendStr(outBuffer, outBufferSize, pos, ",");

                snprintf(tmp, sizeof(tmp), "\"%s\":%s", gnssName(id), (flags & 1) ? "true" : "false");
                appendStr(outBuffer, outBufferSize, pos, tmp);

                first = false;
            }
        }

        appendStr(outBuffer, outBufferSize, pos, "}");
    }

    appendStr(outBuffer, outBufferSize, pos, "}");

    return pos;
}
