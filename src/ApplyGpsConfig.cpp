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

    // Le um byte respeitando um DEADLINE ABSOLUTO (valor de millis() alvo),
    // nao um timeout relativo contado de novo a cada chamada. Isso importa
    // porque readUbxResponse() abaixo faz VARIAS leituras em sequencia pra
    // montar um frame -- se cada uma resetasse o proprio timeout, um fluxo
    // continuo de bytes (ex.: NMEA sendo despejado sem parar -- nenhum
    // byte de texto NMEA e' 0xB5, que fica fora da faixa ASCII imprimivel)
    // faria CADA leitura individual suceder rapido (sempre chega algum
    // byte antes do prazo por-byte estourar), entao a busca pelo sync
    // 0xB5 0x62 nunca teria limite de tempo TOTAL -- travava pra sempre,
    // visto de verdade em hardware real.
    bool readByteUntil(HardwareSerial& s, uint8_t& b, uint32_t deadlineMs)
    {
        while((int32_t)(deadlineMs - millis()) > 0)
        {
            if(s.available())
            {
                b = (uint8_t)s.read();
                return true;
            }
        }
        return false;
    }

    // Le um pacote UBX inteiro (frame B5 62 ... checksum) da porta, com
    // 'timeoutMs' de prazo TOTAL pra operacao inteira (sync + header +
    // payload + checksum) -- nao por byte (ver readByteUntil() acima).
    bool readUbxResponse(HardwareSerial& s, UbxResponse& resp, uint32_t timeoutMs)
    {
        resp.received = false;
        resp.validChecksum = false;

        uint32_t deadline = millis() + timeoutMs;

        uint8_t b;
        while(true)
        {
            if(!readByteUntil(s, b, deadline)) return false;
            if(b != 0xB5) continue;

            if(!readByteUntil(s, b, deadline)) return false;
            if(b != 0x62) continue;

            break;
        }

        readByteUntil(s, resp.cls, deadline);
        readByteUntil(s, resp.id, deadline);

        uint8_t l1 = 0, l2 = 0;
        readByteUntil(s, l1, deadline);
        readByteUntil(s, l2, deadline);
        resp.length = (uint16_t)(l1 | (l2 << 8));

        if(resp.length > sizeof(resp.payload))
            return false; // pacote maior do que sabemos guardar -- descarta

        for(uint16_t i = 0; i < resp.length; i++)
        {
            if(!readByteUntil(s, resp.payload[i], deadline))
                return false;
        }

        uint8_t ckA = 0, ckB = 0;
        if(!readByteUntil(s, ckA, deadline)) return false;
        if(!readByteUntil(s, ckB, deadline)) return false;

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

    // Drena lixo acumulado antes de mandar -- limitado no tempo (50ms):
    // se o GPS estiver despejando NMEA continuamente (rate de medicao
    // alto, varios satelites a vista = sentencas GSV longas -- e
    // u-blox guarda o rate configurado na NVRAM/BBR, sobrevive a
    // poweroff), essa fila pode nunca ficar vazia de verdade -- sem
    // limite, isso trava aqui pra sempre (visto em hardware real: o
    // segundo comando de uma sequencia nunca era mandado, ApplyGpsConfig
    // ficava preso indefinidamente logo apos uma troca de baudrate).
    // Uns bytes de NMEA sobrando no buffer nao atrapalham a resposta
    // UBX -- readUbxResponse() ja pula qualquer coisa que nao seja o
    // sync 0xB5 0x62.
    void sendPacket(HardwareSerial& s, const uint8_t* packet, size_t length)
    {
        uint32_t deadline = millis() + 50;
        while(s.available() && (int32_t)(deadline - millis()) > 0)
            s.read();

        s.write(packet, length);
        s.flush();
    }

    // Espacamento extra entre comandos, alem da espera por ACK -- ver
    // motivo no comentario de applyCommandsInternal() abaixo. So
    // importa em baud baixo; em 57600+ fica em 0 (o proprio tempo de
    // transmissao + espera de ACK ja e folga suficiente).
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

    // Mesmo motivo do limite de tempo em sendPacket() -- NMEA continuo
    // pode manter available() sempre verdadeiro.
    void clearRx(HardwareSerial& s)
    {
        uint32_t deadline = millis() + 50;
        while(s.available() && (int32_t)(deadline - millis()) > 0)
            s.read();
    }

    // Manda 'pollPacket' e le respostas ate achar uma com classe/id
    // batendo com 'expectCls'/'expectId', ou estourar 'timeoutMs' no
    // total. Necessario porque a porta pode continuar emitindo NMEA/UBX
    // periodico (outProtoMask nao mexido pelos comandos aplicados) --
    // sem esse filtro, readUbxResponse() sincroniza no primeiro frame
    // 0xB5 0x62 que aparecer, seja ele a resposta certa ou nao (e um
    // frame periodico cortado no meio pela leitura ainda derruba o
    // checksum, fazendo o campo virar 'null' à toa).
    bool pollUbxResponse(
        HardwareSerial& s,
        const uint8_t* pollPacket,
        size_t pollLen,
        uint8_t expectCls,
        uint8_t expectId,
        UbxResponse& out,
        uint32_t timeoutMs)
    {
        sendPacket(s, pollPacket, pollLen);

        uint32_t deadline = millis() + timeoutMs;
        while(true)
        {
            uint32_t now = millis();
            if((int32_t)(deadline - now) <= 0)
                return false;

            if(!readUbxResponse(s, out, deadline - now))
                return false;

            if(out.validChecksum && out.cls == expectCls && out.id == expectId)
                return true;
            // resposta inesperada (mensagem periodica intercalada) -- descarta e tenta de novo
        }
    }

    // Sentenca PUBX,CONFIG -- reabilita UBX (bit1) como protocolo de
    // entrada/saida na porta 1 (UART), mantendo NMEA (bit0) tambem
    // ativo. E' o mecanismo OFICIAL da u-blox pra "resgatar" uma
    // porta que ficou presa em NMEA-only e por isso ignora qualquer
    // comando UBX binario -- mesma logica usada em tools/usb-bridge
    // (UbxBridge.cpp). Baud aqui e' so o valor reportado no campo,
    // nao muda o baud atual da porta.
    void sendUbxUnlock(HardwareSerial& s, uint32_t baud)
    {
        char msg[48];
        int n = snprintf(msg, sizeof(msg), "PUBX,41,1,0007,0007,%lu,0", (unsigned long)baud);

        uint8_t cs = 0;
        for(int i = 0; i < n; i++)
            cs ^= (uint8_t)msg[i];

        s.printf("$%s*%02X\r\n", msg, cs);
        s.flush();
    }

    // Tabela de baudrates candidatos pra deteccao, do mais provavel pro
    // menos provavel: 9600 (baud de fabrica de praticamente todo modulo
    // u-blox) e 115200 (baud mais comum de reconfiguracao) primeiro,
    // resto em ordem decrescente de frequencia observada em campo.
    constexpr uint32_t DEFAULT_BAUD_CANDIDATES[] = {9600, 115200, 38400, 57600, 4800, 19200, 230400};
    constexpr size_t DEFAULT_BAUD_CANDIDATE_COUNT = sizeof(DEFAULT_BAUD_CANDIDATES) / sizeof(DEFAULT_BAUD_CANDIDATES[0]);

    // Monta em 'outCandidates' a tabela DEFAULT_BAUD_CANDIDATES com o
    // baud-alvo de 'commands' (o 'newBaud' do comando com
    // isBaudrateChange==true, se houver) inserido logo apos os 2
    // primeiros -- garante que uma config customizada (baud fora da
    // tabela padrao) tambem seja testada na deteccao, sem duplicar caso
    // ja esteja na tabela. 'outCapacity' deve ser pelo menos
    // DEFAULT_BAUD_CANDIDATE_COUNT + 1. Retorna quantas entradas foram
    // escritas em 'outCandidates'.
    size_t buildBaudCandidatesInternal(
        const Command* commands,
        size_t count,
        uint32_t* outCandidates,
        size_t outCapacity)
    {
        if(outCandidates == nullptr || outCapacity == 0)
            return 0;

        uint32_t targetBaud = 0;
        for(size_t i = 0; i < count; i++)
        {
            if(commands[i].isBaudrateChange)
            {
                targetBaud = commands[i].newBaud;
                break;
            }
        }

        // So insere fora de ordem se o baud-alvo for customizado (nao
        // esta na tabela padrao) -- se ja for 9600/115200/etc, ele testa
        // na posicao natural dele, sem duplicar.
        bool targetInDefaults = false;
        for(size_t i = 0; targetBaud != 0 && i < DEFAULT_BAUD_CANDIDATE_COUNT; i++)
        {
            if(DEFAULT_BAUD_CANDIDATES[i] == targetBaud)
            {
                targetInDefaults = true;
                break;
            }
        }

        bool needInsert = (targetBaud != 0) && !targetInDefaults;

        size_t n = 0;
        for(size_t i = 0; i < DEFAULT_BAUD_CANDIDATE_COUNT && n < outCapacity; i++)
        {
            // Insere o baud-alvo customizado logo apos os 2 primeiros
            // (9600, 115200) da tabela padrao -- prioridade alta sem
            // desrespeitar "9600 e 115200 primeiro".
            if(needInsert && i == 2)
            {
                outCandidates[n++] = targetBaud;
                needInsert = false;
            }

            if(n < outCapacity)
                outCandidates[n++] = DEFAULT_BAUD_CANDIDATES[i];
        }

        if(needInsert && n < outCapacity)
            outCandidates[n++] = targetBaud;

        return n;
    }

    // Descobre em qual baudrate o GPS esta respondendo agora, testando
    // cada valor de 'candidates' nessa ordem. 'gpsSerial' precisa ja
    // estar aberta; cada tentativa troca o baud via updateBaudRate().
    // Em cada baud testado: manda a sentenca PUBX,41 (ver
    // sendUbxUnlock acima) e faz poll de CFG-PRT; considera o baud
    // valido se qualquer pacote UBX com checksum ok voltar. Retorna o
    // baud detectado (a porta ja fica configurada nele) ou 0 se nenhum
    // candidato respondeu (nesse caso a porta fica no ultimo baud
    // testado).
    uint32_t detectBaudInternal(
        HardwareSerial& gpsSerial,
        const uint32_t* candidates,
        size_t candidateCount)
    {
        for(size_t i = 0; i < candidateCount; i++)
        {
            uint32_t baud = candidates[i];

            gpsSerial.updateBaudRate(baud);
            delay(30); // tempo da UART aplicar o baud novo antes de mandar/ler algo
            clearRx(gpsSerial);

            sendUbxUnlock(gpsSerial, baud);
            delay(50); // tempo do modulo aplicar a mascara de protocolo antes do poll

#ifdef GPS_INIT_DEBUG
            // Antes de drenar/perguntar nada, olha o que ja chegou --
            // se o modulo estiver mandando NMEA sozinho nesse baud, da
            // pra ver aqui (prova que a UART/fiacao funciona nesse baud,
            // mesmo que o poll UBX abaixo nao ache resposta).
            {
                size_t n = 0;
                char preview[41];
                while(gpsSerial.available() && n < sizeof(preview) - 1)
                    preview[n++] = (char)gpsSerial.read();
                preview[n] = '\0';

                Serial.printf("[ApplyGpsConfig] baud %lu: %u bytes antes do poll", (unsigned long)baud, (unsigned)n);
                if(n > 0) { Serial.print(" -- \""); Serial.print(preview); Serial.print("\""); }
                Serial.println();
            }
#else
            clearRx(gpsSerial);
#endif

            sendPacket(gpsSerial, POLL_CFG_PRT, sizeof(POLL_CFG_PRT));

            UbxResponse resp;
            bool gotFrame = readUbxResponse(gpsSerial, resp, 500);

#ifdef GPS_INIT_DEBUG
            if(!gotFrame)
                Serial.printf("[ApplyGpsConfig] baud %lu: sem frame 0xB5 0x62 em 500ms\n", (unsigned long)baud);
            else
                Serial.printf(
                    "[ApplyGpsConfig] baud %lu: frame recebido cls=0x%02X id=0x%02X len=%u checksum=%s\n",
                    (unsigned long)baud, resp.cls, resp.id, resp.length, resp.validChecksum ? "ok" : "INVALIDO"
                );
#endif

            if(gotFrame && resp.validChecksum)
            {
                clearRx(gpsSerial);
                return baud;
            }
        }

        return 0;
    }

    // Envia cada comando de 'commands' pro GPS, na ordem em que
    // aparecem, e confirma por ACK (exceto o de troca de baudrate, que
    // e fire-and-forget -- o receptor pode passar a falar no baud novo
    // antes de qualquer resposta chegar, entao nao da pra confiar num
    // ACK sincrono aqui). Se algum comando trocar o baudrate, a propria
    // 'gpsSerial' e reconfigurada pro baud novo automaticamente antes
    // de continuar com os proximos.
    //
    // 'initialBaud' e o baud em que 'gpsSerial' ja esta aberta ANTES de
    // chamar isso -- serve so pra dosar o espacamento entre comandos:
    // em baud baixo (ex: 9600) o receptor tem bem menos margem pra
    // processar um pacote antes do proximo chegar -- mandar tudo em
    // sequencia rapida demais pode fazer pacotes se perderem no meio do
    // caminho. Em 115200+ isso nao faz diferenca nenhuma (a folga fica
    // em 0). Retorna quantos dos 'count' comandos tiveram ACK
    // confirmado; escreve em 'outFinalBaud' o baud em que 'gpsSerial'
    // fica aberta ao final (pode ser diferente de 'initialBaud' se
    // algum comando trocou o baudrate -- e' esse valor, nao o inicial,
    // que qualquer outro consumidor da mesma UART deve usar).
    size_t applyCommandsInternal(
        HardwareSerial& gpsSerial,
        const Command* commands,
        size_t count,
        uint32_t initialBaud,
        uint32_t& outFinalBaud)
    {
        size_t okCount = 0;
        uint32_t currentBaud = initialBaud;

        for(size_t i = 0; i < count; i++)
        {
            const Command& cmd = commands[i];

#ifdef GPS_INIT_DEBUG
            Serial.printf("[ApplyGpsConfig] -> %s\n", cmd.description);
#endif

            sendPacket(gpsSerial, cmd.packet, cmd.length);

            if(cmd.isBaudrateChange)
            {
                delay(200);
                gpsSerial.updateBaudRate(cmd.newBaud);
                currentBaud = cmd.newBaud;
                delay(200);

                okCount++;

#ifdef GPS_INIT_DEBUG
                Serial.printf("[ApplyGpsConfig]    baudrate trocado para %lu (fire-and-forget)\n", (unsigned long)cmd.newBaud);
#endif
                continue;
            }

            UbxResponse resp;
            bool acked = readUbxResponse(gpsSerial, resp, 1000) && isAck(resp);
            if(acked) okCount++;

#ifdef GPS_INIT_DEBUG
            Serial.println(acked ? "[ApplyGpsConfig]    ACK" : "[ApplyGpsConfig]    sem ACK (timeout ou NAK)");
#endif

            delay(interCommandDelayMs(currentBaud));
        }

        outFinalBaud = currentBaud;
        return okCount;
    }

    // Pergunta pro GPS a configuracao atual de cada campo relevante
    // (mesmas consultas que a interface web usa: CFG-PRT, CFG-RATE,
    // CFG-NAV5, CFG-GNSS) e monta um JSON compacto com o resultado, em
    // 'outBuffer' (sempre termina em '\0', nunca escreve alem de
    // outBufferSize bytes). Campo que nao respondeu vira 'null' no
    // JSON, em vez de a funcao falhar inteira. Retorna o tamanho do
    // JSON escrito (sem contar o '\0'), ou 0 se outBuffer for invalido.
    size_t readConfigJsonInternal(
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
            UbxResponse r;
            if(pollUbxResponse(gpsSerial, POLL_CFG_PRT, sizeof(POLL_CFG_PRT), 0x06, 0x00, r, 1000) && r.length >= 20)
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
            UbxResponse r;
            if(pollUbxResponse(gpsSerial, POLL_CFG_RATE, sizeof(POLL_CFG_RATE), 0x06, 0x08, r, 1000) && r.length >= 6)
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
            UbxResponse r;
            if(pollUbxResponse(gpsSerial, POLL_CFG_NAV5, sizeof(POLL_CFG_NAV5), 0x06, 0x24, r, 1000) && r.length >= 36)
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
            appendStr(outBuffer, outBufferSize, pos, "\"gnss\":{");

            UbxResponse r;
            if(pollUbxResponse(gpsSerial, POLL_CFG_GNSS, sizeof(POLL_CFG_GNSS), 0x06, 0x3E, r, 1000) && r.length >= 4)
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
}

ApplyGpsConfig::ApplyGpsConfig(HardwareSerial& gpsSerial) : _serial(gpsSerial)
{
}

GpsConfigResult ApplyGpsConfig::apply(const Command* commands, size_t count, bool readBack)
{
    GpsConfigResult result{};
    result.totalCount = count;
    result.configJson[0] = '\0';

    uint32_t candidates[DEFAULT_BAUD_CANDIDATE_COUNT + 1];
    size_t n = buildBaudCandidatesInternal(commands, count, candidates, sizeof(candidates) / sizeof(candidates[0]));

    result.detectedBaud = detectBaudInternal(_serial, candidates, n);
    uint32_t baud = (result.detectedBaud != 0) ? result.detectedBaud : 9600; // nenhum candidato respondeu -- tenta assim mesmo, no baud de fabrica

#ifdef GPS_INIT_DEBUG
    if(result.detectedBaud == 0)
        Serial.println("[ApplyGpsConfig] nenhum baud candidato respondeu -- tentando em 9600 mesmo assim");
    else
        Serial.printf("[ApplyGpsConfig] GPS detectado em %lu baud\n", (unsigned long)result.detectedBaud);
#endif

    result.confirmedCount = applyCommandsInternal(_serial, commands, count, baud, result.finalBaud);
    result.ok = (result.confirmedCount == result.totalCount);

#ifdef GPS_INIT_DEBUG
    Serial.printf("[ApplyGpsConfig] %u/%u comandos confirmados (baud final: %lu)\n", (unsigned)result.confirmedCount, (unsigned)result.totalCount, (unsigned long)result.finalBaud);
#endif

    if(readBack)
    {
        size_t len = readConfigJsonInternal(_serial, result.configJson, sizeof(result.configJson));

#ifdef GPS_INIT_DEBUG
        if(len > 0)
            Serial.printf("[ApplyGpsConfig] config lida de volta: %s\n", result.configJson);
        else
            Serial.println("[ApplyGpsConfig] nao foi possivel ler a configuracao de volta");
#endif
    }

    return result;
}

void ApplyGpsConfig::release()
{
    _serial.end();
}
