# Plano executável — 0.8.0-dev

Base: arquivo completo 0.7.0-dev fornecido. Workflow: Superpowers (design, investigação, TDD, execução e verificação inline).

1. Preservar baseline e executar CTest/benchmarks antes das edições. Registrar toolchain e limitações.
2. Reconstruir os cinco ramos mouse usando GTA-Reversed, Plugin-SDK, SilentPatch e desassemblagem pública complementar. Distinguir multiplicação por tempo de zoom/automação. Não incorporar fonte GPL.
3. Em `camera_operand_plan.h`, substituir proximidade de constantes por contratos locais de instruções e análise do fluxo x87 relevante. Aceitar H antes ou depois de V conforme a rotina; rejeitar ramificações/operandos ambíguos. Testar guardas com HDE32 de produção antes de implementar.
4. Em `camera_sensitivity.h`/`sensitivity_fix.cpp`, registrar ganhos específicos: primeiro-personagem/rocket 3:4, follow/aim 2.5:4, M16 3:3, condicionados à validação local. Células estáveis, atualização não cumulativa e isolamento transacional. Revisar ownership e fallback.
5. Reproduzir overhead de `device_manager.cpp`/`raw_input.cpp`. Otimizar apenas causas demonstráveis: caminho relativo sem botões e relógio/orçamento da drenagem. Acrescentar testes direcionados de hotplug, botões, rajadas/falhas, FPS variável e consumidores independentes.
6. Revisar diagnósticos e lifecycle. Não chamar trace de entrega de observação pós-câmera; não adicionar hook inseguro só para medição. Classificar temporal/projeção por caminho; implementar somente defeitos demonstrados.
7. Compilar Release e Debug x86, executar CTest, sanitizers possíveis, benchmarks repetidos em ordem alternada e verificação PE/recurso/hash. Preservar resultados adversos.
8. Atualizar INIs, versão, relatórios, referências/licenças e procedimento nativo. Empacotar novos ASIs e fontes completos, validar ZIP e SHA256SUMS.

Critérios: aplicação de normalização nos modos prioritários fundamentados; nenhuma escrita nos escalares globais, no CTimer, FOV ou combate; Core independente de câmera; nenhum resultado Windows/GTA declarado sem execução. Perfis experimentais mantidos separados até qualificação real.

## Execução realizada

- Baseline 12/12 passou antes das alterações; fontes 0.7 e resultados originais preservados.
- As cinco fórmulas foram reconstruídas com fonte/desassemblagem reais e seus operandos passaram a ter contratos ordenados. Aim H-depois-de-V e fatores específicos foram implementados; testes red/green registrados.
- Fast path de dispositivo e consulta redundante de clock corrigidos; tratamento da perda potencial do lote inválido passou a ser diagnóstico obrigatório. Dois conjuntos de cinco rodadas foram preservados, com percentis adversos e alternância de dispositivos.
- CTest final 14/14, ASan/UBSan e TSan nos caminhos exercitados; LSan indisponível por ptrace. ELF32 nativo não suportado, com execução de 1000 casos x87 em QEMU registrada separadamente.
- Release/Debug x86 novos, recursos 0.8.0.0 e smokes Windows cross-compilados; execução Windows/GTA não disponível. Nenhuma compensação temporal/projeção especulativa ou configuração fictícia adicionada.
- Relatórios, fontes, scripts, referências/licenças e procedimento nativo atualizados. O pacote é gerado e verificado por tools/package-release.py; integridade completa em SHA256SUMS e proveniência.

Desvios fundamentados: preservado o fallback suspenso até reinício; não adicionado hook pós-câmera sem fronteira segura; caminhos de câmera já equilibrados não recebem patch; multiplicadores manuais abrangem apenas os cinco pontos redirecionados. São limites explícitos da cobertura, não aceitação nativa concluída.
