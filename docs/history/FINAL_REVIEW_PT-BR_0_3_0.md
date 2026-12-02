# Revisão final — ModernInputFix 0.3.0-dev

Data: 30/11/2026. Continuação da versão fornecida 0.2.0-dev, sem reiniciar o projeto.
**Binário real compilado; versão de desenvolvimento, sem qualificação dentro do GTA/SA-MP.**
O trabalho implementa o Core e módulos abaixo; não declara concluídos os testes nativos que
este ambiente não permite executar. SensFix e Raw Input em lotes permanecem experimentais
**desativados por padrão**, conforme a regra de validação solicitada.

## Baseline preservada

ZIP 0.2 fornecido: SHA-256 `abc214a5ca3e135f6623c7c1711bbb1e2a38738d4fee88d663c4ace932283299`.
Tag `baseline/0.2.0-dev`: commit `9d8cc93d271096e21a62e7dc42b892f781ffc82e`.
Os seis grupos CTest anteriores passaram em uma cópia intacta antes das alterações. ZIP original
HighPollingRateFix 1.0.7, licença MIT, créditos e todos os bytes de MinHook/HDE foram preservados.
O pacote inclui fonte e histórico recuperável; não substitui a referência pelo HEAD do upstream.
Checkpoint do código compilado: `6d41edc686273deace407e983975625e29f2e08b`.

## Problemas, causas e implementações

| Problema / causa | Estratégia / arquivos | Evidência / limite |
| --- | --- | --- |
| Proxy ANSI anunciava interface Unicode com ABI de strings incompatível | QI retorna interfaces nativas tipadas; IUnknown controlador original, tear-off ANSI com referências próprias; criação Unicode permanece nativa. mouse_device.cpp, HighPollingRateFix.cpp | Testes identity/unicode/alias_lifetime; COM real ainda não executado |
| Destruição do proxy podia desadquirir alias nativo sobrevivente | Removido Unacquire da destruição; liberar somente nossa referência | Teste de regressão alias_lifetime |
| Formato reconhecido somente por tamanho/contagem | Validação de offsets X/Y/Z/botões, GUIDs, tipos, instâncias, flags e estruturas; formatos/capacidades não suportados usam original | Oito mutações de descritores, formato personalizado e caps extras |
| Eventos buffered reconstruídos de totais perdiam histórico/timestamps/contratos | Removida fila sintetizada; DIPROP_BUFFERSIZE positivo configura original e seleciona native antes da aquisição | Capacidade/PEEK/DI_BUFFEROVERFLOW encaminhados; real DirectInput ainda pendente |
| Estado podia mudar antes de falha nativa | Setters/HRESULTs e handover serializados; falhas preservam estado; rollback de evento verificado | Testes failed_property/format/buffer, native_failure, adquirido/rejeição e concorrência |
| Acquire foreground aceitava janela sem foco | Checar janela cooperativa antes de habilitar consumidor | Falha reproduzida em 24; focus_acquire passa após correção |
| Data race nos campos do cursor | SetTargetWindow publica somente HWND; captura é dona das métricas, posições e cliques | TSan reproduziu corrida em 0.2 (22); cenário corrigido e suíte TSan passam |
| Foco em cache podia perder excursão rápida | Verificação por relatório, WinEvent, manutenção de 16 ms, epoch e flush/reacquire | Testes de excursão/retorno, estados e consumidores; Alt+Tab real pendente |
| Dispositivos compartilhavam botões/posição absoluta | Novo device_manager por hDevice; origem absoluta independente, remoção seletiva de latches, DEVNOTIFY | Dois mouses, remoção preserva o outro, reset de origem; hardware/RDP pendente |
| ClipCursor liberava confinamento alheio | Novo cursor_fix com pedido por consumidor e retângulo observado, atualização e suspensão após disputa | Foco, origem negativa, ausência de chamadas redundantes, preservação de clip externo |
| DPI não tinha contexto seguro de coordenadas | Novo dpi_awareness com APIs dinâmicas, Auto conservador e scope da janela/restauração | Scope/desativação/falha testados; escalas e monitores reais pendentes |
| Desproporção dos escalares nativos de câmera | Novo sensitivity_fix com cinco leituras locais validadas e multiplicadores independentes/vinculados; preserva valores do jogo | Matemática e pesquisa primária; patch/ângulos nativos ainda não qualificados, desligado |
| Possível correspondência de bytes no meio de instrução / alteração concorrente do opcode | Multiplicadores decodificam a partir das cinco entradas de câmera documentadas com HDE32 já existente; commit revalida opcode e operando | Rejeição conservadora; transação nativa e falhas de proteção/thread/cache não executadas |
| Overhead e riscos de mistura de APIs Raw Input | Novo raw_buffer, buffer fixo alinhado de 4 KiB, layout x86/WOW64, mensagem retirada individual e restante somente pela API em lotes | Decoder/ordem/total/malformed/fallback em modelos; API real/A-B pendentes, desligado |

Foram preservados SRW por consumidor, acumuladores de 64 bits, proteção de overflow,
restos excedentes de LONG, notificações duplicadas independentes, limpeza WM_INPUT,
validação de pacotes, estados de inicialização, mutex entre plugins e trampolines retidos.
Não foram adicionados detecção/hash de versão do GTA, arquivos game_version ou opção de
verificação de versão. O alvo é fixo 1.0 US; validar bytes/páginas locais não identifica versões.

## SensFix, DPI e configurações

A pesquisa confirma H em 0xB6EC1C e V em 0xB6EC18, atualizações do menu e leituras de câmera.
A correção trata divergência dos escalares nas cinco leituras publicadas; ainda existem fatores
próprios de câmera/FOV e coeficientes 3/4 em caminhos revertidos. Portanto não se anuncia
igualdade angular universal. Inversão/FOV/zoom originais são preservados, não reescritos.
LinkAxes=1 usa o multiplicador X também em Y; LinkAxes=0 libera Y independente. Valores 1.0
são neutros. PreserveGameSensitivity=1 acompanha os valores; 0 congela a base inicial sem
sobrescrever configurações do GTA. Patches desconhecidos desativam somente o experimento.
Não há escalonamento inteiro de deltas Raw Input, perda por arredondamento de pequenos counts
ou alteração da sensibilidade de menus/diálogos/TextDraws por esse módulo. Validação real de
câmera e ausência de interação com interfaces continuam obrigatórias.

DPI Auto preserva processo já configurado/janelas existentes; só tenta PMv2 em contexto inicial
apropriado, e não anuncia sucesso após falha. Conversões usam contexto da janela com retorno
ao contexto anterior. Nenhum fator de escala Windows é multiplicado nos movimentos relativos.
A matriz 100–200%, monitores mistos, fullscreen/windowed/borderless permanece não executada.

INI schema 2 é compatível com schema 1, funciona sem arquivo, valida booleans/limites/finitude
(0.01–10 para multiplicadores) e rejeita NaN/infinito. Opções efetivas são documentadas em
CONFIGURATION. Não há opções fictícias de FPS/aspecto. Diagnósticos agregam estados, erros,
dispositivos, relatórios e chamadas API; frequência estimada não é latência mouse-to-photon.
Não há parsing/disco por frame nem logs individuais de movimentos.

## Organização e otimizações

Novos módulos: sensitivity_fix, dpi_awareness, cursor_fix, device_manager e raw_buffer, cada um
com .cpp/.h. Core existente reorganizado apenas onde necessário, C++17/CMake e solução VS
mantidos. Lista completa de alterações: phase3-evidence/modified-code-files.json.
Máscara advisory evita locks de slots inativos; autoridade de ciclo de vida continua no SRW.
Clip só muda quando necessário; captura em lotes é limitada e dá progresso à manutenção.
Sem busy waiting no runtime, afinidade forçada, prioridade realtime ou temporizador global.
Não há ganho percentual de desempenho anunciado.

## Testes reais realizados

- Baseline anterior: seis grupos CTest aprovados antes das mudanças.
- Atual: **7/7 grupos CTest**, incluindo 29 casos raw, 19 invocações P1, três programas de
  integridade, 25 cenários novos, cinco mutações detectadas e verificação da baseline.
- ASan + UBSan: escopos raw/P1/integridade/novos módulos aprovados com detecção de leaks
  desativada devido à restrição do host; TSan: integridade/novos módulos aprovados.
- TSan contra 0.2 reproduziu a corrida do cursor; o mesmo cenário atualizado passa.
- Estresse sintético: **2.000.000 relatórios, quatro consumidores**, somas e diagonais
  coerentes, sem perda/duplicação nos asserts; aproximadamente 69,45 s no host, não hardware.
- Microbenchmark do decoder: lotes 1/64, conservação verificada; não mede APIs Windows,
  polling físico, FPS ou latência completa. Resultado CSV incluído.
- Cppcheck Win32: 17 unidades próprias, análise exhaustive, zero diagnósticos no comando final.
- Verificador PE e **nove testes adversariais** aprovados; recursos/símbolos/importações/hash verificados.
- Três smoke EXEs Windows x86 compilados com headers reais, **não executados**.

LeakSanitizer foi tentado e falhou por ptrace/tracing do ambiente. Não se afirma ausência de
vazamentos. Windows nativo, MSVC /analyze, GitHub Actions, GTA/SA-MP/open.mp, anticheats,
overlays e hardware físico não foram executados neste ambiente. Os testes de APIs simuladas
não substituem essa qualificação. Logs antigos vermelhos/falhas de preparação são mantidos;
83–91 identificam a verificação final, não escondem tentativas anteriores.

## Resultado da compilação

CMake + MinGW-w64, C++17, **Release Windows x86 limpa**, 17 TUs C++ próprias, quatro unidades
C MinHook/HDE32 e recurso Windows recompilados. **Zero erros e zero warnings** com warnings
como erros no código próprio. Debug x86 também compilado. ASI anterior não foi reutilizado.

- ModernInputFix.asi: **1129509 bytes**, PE32 DLL Intel i386, versão 0.3.0-dev.
- ASLR, relocações, DEP/NX e recurso 0.3.0.0 presentes; DllMain/CRT entry vinculados.
- Imports: KERNEL32.dll, msvcrt.dll, USER32.dll; dinput8 e DPI via lookup dinâmico.
- Sem DLL inesperada de libgcc/libstdc++/winpthreads; suporte estático com licenças preservadas.
- Exportações vazias são intencionais para ASI inicializado por DllMain.
- SHA-256: `5172055aa0a9e6ec14ca9a271917ed159bfb027277fc683dc1bff7522991633e`.

Detalhes/commands em FINAL_BUILD_REPORT, BUILDING e phase3-evidence/84/85/88–91.
SHA256SUMS valida os bytes entregues. Histórico e tag original são incluídos no Git bundle.

## Limites e trabalho pendente

1. Executar smoke/integração em Windows 10/11 e dentro do GTA/SA-MP; nenhum conjunto de mods
   é certificado. Compatibilidade preparada não equivale a testada.
2. Medir câmera por modo/arma/zoom/FPS e conflito real com SilentPatch/SensFix antes de ligar
   SensFix por padrão. Decodificação de contexto pode rejeitar modificações legítimas.
3. Testar transação nativa SensFix com falhas de suspensão/proteção/cache/restauração. Threads
   criadas fora do snapshot e plugins não cooperativos seguem como riscos potenciais. Falha
   ao restaurar proteção é registrada; não se promete recuperação de qualquer falha do SO.
4. Se outro plugin modificar operandos já nossos, restauração é recusada e as células continuam
   válidas/pinned; valores manuais podem ficar desatualizados após handover. Desative o experimento.
5. Comparar APIs de captura no Windows/WOW64 com hardware e rajadas antes de mudar BufferedInput=0.
   Erro em lote já consumido não é recuperável por replay; captura falha e segue fallback seguro.
6. Qualificar foco/cursor/DPI/overlays e dispositivos reais. Win32 não expõe dono do ClipCursor
   nem CAS do registro Raw Input; retângulos iguais ou disputas externas não são distinguíveis.
7. Objetos DirectInput criados antes dos hooks ficam nativos. Não há garantia de capturar
   inicialização antecipada de qualquer ASI Loader nem unload seguro do plugin.
8. Raw imediato cobre cinco botões; capacidades maiores/Unicode/buffers/customizações podem
   selecionar native, preservando contratos e perdendo a otimização Raw nesse consumidor.
9. Modo imediato não representa todos os cliques entre frames; limite finito INT64 pode saturar
   e registra erro. Flush por perda de foco é descarte intencional, não duplicação/correção artificial.
10. Correções por FPS/aspecto não foram comprovadas experimentalmente e não foram inventadas.
    Benchmarks GTA original vs HighPollingRateFix vs ModernInputFix, processamento interno/
    tail latency e sessões prolongadas de hardware permanecem pendentes.

**Instalação:** remova o HighPollingRateFix original antes de copiar ModernInputFix.asi/INI.
Não há automação de mira/disparos, ocultação perante anticheat ou telemetria. Licença MIT,
sonochiwa e todas as dependências continuam creditados. A entrega é apropriada a testes
controlados de desenvolvimento; a qualificação pública estável ainda não foi atingida.

A preparação dos testes Windows também foi corrigida para separar explicitamente os doubles
host das APIs nativas de patch (MIF_HOST_TESTING). A regressão de seleção indevida foi
reproduzida por preprocessor e o caminho corrigido passa; isso não é execução do MSVC.
