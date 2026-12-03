# Revisão 0.10.0-dev

Relatório corrente: docs/REPORT_0_10_0.md. Implementação de lifecycle de câmera/retirada seletiva e otimizações reais de timing/telemetria/foreground, com testes RED→GREEN e revisão independente. AGENTS.md e 15 skills preservados. Resultados Windows, comparação MSVC e artefatos devem ser consultados no relatório e na execução CI citada; não são inferidos das seções históricas abaixo. GTA/SA-MP/open.mp continuam pendentes.

# Revisão técnica — ModernInputFix 0.9.0-dev

Resumo, resultados efetivos e pendências estão em docs/REPORT_0_9_0.md. A revisão histórica completa da versão anterior foi preservada em docs/history/FINAL_REVIEW_PT-BR_0_8_0.md.

A atualização corrige a publicação em épocas encerradas e a validação numérica da sensibilidade por rotina. Preserva os cinco pontos de câmera e os contratos de fallback. A câmera permanece experimental e os testes dentro de GTA SA, SA-MP e open.mp continuam pendentes. O trace é entrega DirectInput e requer correlação externa para medir ganho real de câmera.
