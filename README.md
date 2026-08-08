# ublox-gps-configurator

Ferramenta de diagnóstico e configuração para módulos GPS u-blox — direto do
navegador, via [Web Serial API](https://developer.mozilla.org/en-US/docs/Web/API/Web_Serial_API).
Sem instalar nada, sem gravar firmware nenhum: é um único arquivo HTML.

> **Note:** The interface is currently available only in Brazilian Portuguese (pt-BR).
> Google Chrome and Microsoft Edge can automatically translate the page if needed.

## O que faz

- Detecta o módulo conectado (geração, firmware, protocolo) automaticamente.
- Lê e mostra baudrate, taxa de atualização, dynamic model, fix mode e quais
  constelações GNSS estão ligadas.
- Altera qualquer um desses valores com um clique, com confirmação por ACK.
- Diagnóstico de interferência/antena (MON-RF), nos módulos que suportam.
- Monitor de fix ao vivo (posição, satélites, precisão) via NAV-PVT.
- **Exporta a configuração atual como código C++**, pronto pra colar num
  firmware — ver seção [Exportar para C++](#exportar-para-c) abaixo.

## Módulos suportados

| Geração | Exemplos de módulo | Situação |
|---|---|---|
| u-blox 6 | NEO-6 | suportado |
| u-blox 7 | NEO-7 | suportado |
| u-blox M8 | NEO-M8, MAX-M8 | suportado |
| u-blox M9 | NEO-M9 | suportado |
| u-blox M10 | NEO-M10, MAX-M10 | parcial — ver nota abaixo |

Todos usam o mesmo conjunto de comandos UBX (`CFG-PRT`, `CFG-RATE`, `CFG-NAV5`,
`CFG-GNSS`, `CFG-CFG`) — por isso funcionam com o mesmo código, sem precisar
de um caminho separado por geração. A identificação do módulo (geração,
nome específico quando disponível, versão de protocolo) é feita lendo
`MON-VER` e comparando com os códigos de hardware documentados pela u-blox.

**u-blox M10:** esse chip já trata esses comandos como legados/depreciados
(o caminho recomendado pela u-blox pra ele é outro, `UBX-CFG-VALSET`/`VALGET`,
não implementado aqui). Configurações básicas costumam funcionar, mas não é
garantido — a interface avisa quando detecta um M10.

## Como usar

1. Baixe [`index.html`](./index.html) (ou clone o repositório).
2. Abra o arquivo no **Google Chrome** ou **Microsoft Edge** no desktop —
   Web Serial não existe no Firefox/Safari nem em navegador mobile.
3. Conecte o GPS por USB e clique em **Conectar**.

Se o seu módulo tem um chip USB-serial próprio na placa (a maioria dos
breakouts avulsos de NEO-6M/NEO-7/M8N/M9N tem), é só isso — conecta direto.

### Meu GPS está soldado numa placa maior, sem USB próprio

Use a ponte USB↔UART em [`tools/usb-bridge/`](./tools/usb-bridge/) — um
firmware ESP32 pequeno que grava temporariamente no microcontrolador do seu
projeto (ou em qualquer ESP32 que você tenha à mão ligado à UART do GPS) e
relaia os bytes crus entre a porta USB e o GPS, sem interpretar o protocolo.
Depois de configurar, grave de volta o firmware definitivo do seu projeto —
a ponte é só pra sessão de configuração. Detalhes e placas suportadas no
[README da ponte](./tools/usb-bridge/README.md).

## Exportar para C++

Depois de conectar e rodar o **Diagnóstico completo** (roda sozinho ao
conectar), o botão **Exportar para C++** fica disponível e gera um bloco
com a configuração *atual* do GPS — não só o que foi alterado na sessão.
Ou seja: se o GPS já estava configurado do jeito que você quer (de uma
sessão anterior, ou de fábrica) e você só rodou o diagnóstico sem mudar
nada, a exportação já sai completa.

Isso importa porque a configuração de um GPS u-blox pode ficar só em RAM
com backup de bateria (BBR) — se essa bateria/supercap descarregar, o
módulo volta pro padrão de fábrica. Reenviar o bloco exportado no `setup()`
do seu firmware, todo boot, garante que a configuração certa é forçada de
novo mesmo nesse cenário, sem precisar religar o GPS num computador.

A pasta [`tools/apply-config/`](./tools/apply-config/) traz uma lib standalone
pronta pra isso: aplica o bloco exportado no `setup()` do seu firmware (com
confirmação por ACK) e lê de volta a configuração atual do GPS em JSON.

## Screenshots

![Tela principal: diagnóstico e configuração de um NEO-7](./media/screenshot-principal.png)

## Estrutura do repositório

```
index.html              -- a ferramenta em si (abra este arquivo)
tools/
  usb-bridge/            -- firmware ESP32 pra alcançar um GPS sem USB própria
  apply-config/          -- lib pra aplicar o código exportado num firmware real
media/                   -- screenshots da interface
```

## Licença

[MIT](./LICENSE) — use, modifique e distribua à vontade.
