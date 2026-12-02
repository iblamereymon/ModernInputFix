> Historical snapshot. Current 0.3.0-dev status: [FINAL_REVIEW_PT-BR](FINAL_REVIEW_PT-BR.md), [FEATURE_STATUS](FEATURE_STATUS.md) and [TEST_PLAN](TEST_PLAN.md). Earlier results below remain attached to their original source/build.

# Revisão e compilação Windows x86

Foi realizada uma compilação real do ModernInputFix 0.1.0-dev com CMake, C++17 e MinGW-w64,
em Release para Windows x86. O build limpo terminou com código 0, sem erros ou warnings.
O arquivo não é apenas um arquivo renomeado: é uma DLL PE32, Intel i386, compilada e vinculada.

O fonte P1 completo e a auditoria anterior foram revisados. A correção necessária no código foi
o tratamento do ponteiro de `RtlGetVersion` em `logger_windows.cpp::StartDiagnostics`, diagnosticado
pelo GCC. Também foi corrigida a seleção do pré-processador do `windres` no ambiente local.
MinHook, algoritmos de captura, sensibilidade, foco e cursor não foram alterados nesta etapa.
A identidade do binário/recurso passou a ModernInputFix 0.1.0-dev, preservando os créditos originais.

A inspeção confirmou PE32/DLL, arquitetura x86, entry point, recursos, relocações, ASLR e NX.
As importações estáticas são KERNEL32.dll, USER32.dll e msvcrt.dll; dinput8.dll é carregada
pelo código em execução. As bibliotecas de suporte do compilador estão vinculadas estaticamente;
seus avisos de licença acompanham a distribuição.

Foram executados 19 cenários P1, testes de caracterização/conservação sintéticos, três testes de
mutação, sete verificações do validador PE, verificação do baseline e ASan/UBSan. A detecção de
vazamentos foi excluída devido à restrição de tracing do ambiente. O smoke de inicialização real
Windows foi compilado para x86, porém não executado: não há Windows/Wine disponível.

**Persistem seis defeitos funcionais conhecidos**, reproduzidos e identificados como KNOWN_RED:
A01 (snapshot X/Y separado), A02 (botão mantido após reset), A03 (reutilização de slot), A04
(overflow), A05 (notificação global sobrescrita) e A07 (release perdido na mudança de foco).
Os problemas COM e as validações de integração também continuam pendentes. O resultado verde
do CTest reconhece essas falhas esperadas; não significa que todas as correções estejam prontas.

Esta é uma build de desenvolvimento para validação controlada. Não foi executada no GTA,
SA-MP ou open.mp, nem com hardware físico/overlays. Não se declara compatibilidade com
anticheats, estabilidade completa ou melhoria medida de desempenho.

O ZIP inclui `.asi`, INI, fonte atualizado, histórico Git, baseline original, licenças, mapa de
vinculação, hashes SHA-256 e logs das tentativas e da compilação final. Detalhes técnicos:
[BUILD_REPORT.md](BUILD_REPORT.md). Reprodução: [BUILDING.md](BUILDING.md).

Antes de instalar, remova todas as cópias do HighPollingRateFix original para evitar hooks
duplicados. Copie ModernInputFix.asi e ModernInputFix.ini para a pasta do GTA ou para a pasta
scripts suportada pelo ASI Loader. Para desinstalar, remova os dois arquivos.
