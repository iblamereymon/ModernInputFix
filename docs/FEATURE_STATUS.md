# Estado corrente 0.10.0-dev

Camera Engine/SensFix continuam experimentais nos cinco pontos existentes. A 0.10 implementa ownership ativo, isolamento e retirada seletiva, timestamp-only e otimizações de lock/foreground. Preserva a semântica direta sem duplicar tempo/aspect. Consulte REPORT_0_10_0.md para classificação por evidência e MANUAL_SAMP_0_10_0.md para gates no jogo. As tabelas históricas abaixo não certificam a versão corrente.

# Feature status — 0.9.0-dev

| Funcionalidade | Estado e cobertura |
|---|---|
| Camera Engine | Cinco pontos mantidos; validação final por rotina e refresh validado antes de publicação. Experimental; dispatch e sincronização no jogo pendentes. |
| SensFix X/Y | Independência com LinkAxes=0, fontes originais preservadas, falhas sem alteração de saída, limites float e underflow testados. Defaults de câmera desligados. |
| Frame independence | Invariância do mouse direto em contexto equivalente nos cinco pontos; FPS fixo/variável e fórmulas de transição testados. Sem patch global de tempo. |
| Aspect sensitivity | Relações de projeção separadas do ganho angular, seis aspectos testados. FOV/zoom e câmeras não mapeadas preservados. |
| Buffered Raw Input | Ownership preservado; estresse até 1 milhão de relatórios x86/WOW64, foco/remoção/botões e três consumidores com cadências distintas. Epochs isolam lifecycle. |
| Latência interna | Telemetria existente e benchmark comparativo de custo host. A proteção de lifecycle tem custo mensurado. Ganho físico e custo Win32 não avaliados. |
| Padrão/veículos/espectador | Pesquisa por fontes fixadas em commits; nenhuma ampliação especulativa de patches. Compatibilidade real pendente. |

Evidências e limitações em REPORT_0_9_0.md, CAMERA_PATHS_0_9_0.md e REFERENCES_0_9_0.md. Procedimento de jogo em MANUAL_SAMP_0_9_0.md e ../NATIVE_VALIDATION.md.
