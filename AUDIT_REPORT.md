# ModernInputFix — Feature Completion, 0.11.0-dev

Baseline: `371d4e9184c4f2d8c7553a9d300251542466639e`, main 0.10.0-dev. Inventário preservado em `5d4630b`; desenho e plano aprovados em `c59ccb2`. Esta versão continua **dev**. Não há resultado de GTA SA, SA-MP, open.mp, hardware de 8000 Hz ou mouse-to-photon.

## Alterações de produção

| Achado | Prioridade | Causa reproduzida e correção | Evidência de regressão |
|---|---|---|---|
| FC-01/03 | P1 | Startup substituía registro alheio e ativação ignorava falha de consulta. Agora Ready prepara a janela; somente consumidor elegível solicita registro verificado. Registros estrangeiros, inclusive target nulo, são preservados; enumeração limitada com retry e falhas propagadas. | `run_feature_completion_raw_tests.py`: startup/idle/foreign/query/apply/resize. |
| FC-02 | P1 | Held, fontes e baseline absoluto sobreviviam a lacunas sem observação de DEVNOTIFY. Uma geração de continuidade invalida estado físico somente na thread de captura; consumidor contínuo não é limpo por alterações de outro slot. | gap_release/gap_unplug/gap_absolute_reuse/peer; streams até 1M. |
| FC-04 | P1 | Rollback incompleto podia parecer limpo quando bytes coincidiam com before. Incerteza por palavra/proteção/cache permanece até prova positiva; isolamento por rotina/operando. | flush/partial install/retirement/protection, regressões de transação. |
| FC-05 | P1 | Seis bytes antigos podiam estar embutidos em instrução estrangeira maior. Retirada redecodifica fronteiras desde entrada validada sob pausa coordenada e preserva bytes estrangeiros. | geometry_update/suspend/vertical_first, detoured_entry. |
| FC-06/13 | P1 | Ready persistia durante cleanup e clip podia ser reinstalado. BeginStop revoga disponibilidade antes do teardown; sessão de clip fecha sob seu lock e restaura somente retângulo ainda próprio. Ready anterior impede restart terminal. | raw_startup/clip e casos de aquisição concorrente. |
| FC-07 | P2 | Handover irreversível podia deixar retirada transitória sem nova chamada do proxy. Timer de câmera tenta recuperação limitada por wake, com backoff até 500 ms; ambiguidades permanecem Degraded e células process-pinned. | handover/timer_failure; laboratório nativo handover_busy/unreadable. |
| FC-08 | P2 | Configurações pedidas eram confundidas com sink ativo. Máscara efetiva é publicada pelo writer; open/header/thread/write/short-write/cap revogam coleta. Latency-only possui saída própria; trace exige Debug e CameraSamples. Eventos normais não são erros. | 32 políticas isoladas, falhas/capacidade e sink interrompido. |
| FC-09 | P2 | Saturação de bins era invisível e Take media três instantes sob lock. Perda de bins/soma é explícita e invalida estatísticas derivadas; Take usa endpoint comum e publica histogramas após liberar SRW. Conversão pura preserva extremos e evita QPC redundante. | histogram/clock, endpoint-count/release/reverse/remainder e extremos. |
| FC-10 | P1, contrato ampliado | API podia copiar dados antes do stamp por relatório. Um stamp antecede cada tentativa de cópia Windows e acompanha todo lote. Reuso/reset posterior não torna bytes já copiados atuais. A idade de eventos ainda na fila OS não é certificada. | pre_data_stamp/pre_buffer_stamp/mid_buffer_reset e epochs. |
| FC-11/13 | P2 | Smokes anteriores não carregavam ASI pelo hook. Novo smoke usa o binário CMake idêntico, factory SDK real, aquisição/leitura Raw, SendInput e fixtures privadas de cinco sites. Proxy escreve layouts de 16/20 bytes por cópia alinhada e qualifica receiver ANSI/retém módulo de destino. | native_asi_pipeline; unaligned buffers; aliases/target lifetime. |
| FC-12 | P2 | Sensitivity podia permanecer Pending quando Raw estava desabilitado. Dependência e estado desabilitado agora são explícitos. DPI.Mode=Auto continua política única validada, sem schema artificial. | bootstrap/configurações; documentação de dependências. |
| FC-16 | P1 herdado | Formatos padrão SDK usam GUID nulo nos botões; validator exigia GUID_Button e encaminhava formatos padrão à rota nativa, deixando Raw/câmera fora do fluxo. Agora aceita o mapeamento SDK comprovado; wildcard buttons fora de ordem seguem nativo. Fixtures foram alinhados ao SDK real. | SDK47523587057; sdk_buttons e wildcard_button_order RED→GREEN; controles named/extended e pipeline nativo. |
| FC-17 | P1 | Perda terminal de captura com SafeFallback=0, startup falho e capacidade esgotada podiam deixar a câmera pendente/ativa sem caminho Raw. Teardown revoga patches fora dos locks de captura mesmo sem novas chamadas; falhas que devolvem mouse nativo anunciam handover. | capture_loss_camera/slots_camera/raw_failure_camera RED→GREEN; capture-stop-no-fallback nativo aprovado Debug/Release; ver evidência final. |
| FC-18 | P2, tradeoff medido | Primeira campanha mostrou custo maior em perfis normais e economia após falha do sink; não há redução geral comprovada. Atribuição fina e impacto no jogo não foram medidos. Microteste de loads não justificou reduzir os tokens64; contratos foram mantidos. | CSV/hashes das campanhas47526365829 e47606074525; relatório comparativo. Nenhuma variação foi reclassificada como ganho físico. |
| FC-15 | P1 de integração / P2 herdado | Prova nativa mostrou DEVNOTIFY aceito mas ausente na enumeração. Igualdade estrita rejeitava a própria lease na integração; a baseline também renovava registro desnecessariamente. Confirmação inicial tolera a omissão; o resultado consultado é guardado e comparações posteriores são exatas, mantendo a solicitação completa de hot-plug. | SDK47522287475 + notify_query_roundtrip RED→GREEN; CI final Debug/Release aprovado. |
| FC-19 | P1 | Uma consulta pós-escrita confirmava conflito, mas a reivindicação ainda pendente sobrevivia. Se o terceiro voltasse à tuple solicitada antes do cleanup, ela podia ser adotada/removida. Agora conflito confirmado invalida a reivindicação antes da limpeza; query errors transitórios conservam o contrato anterior. | foreign_after_unconfirmed_write RED→GREEN; 25 casos Raw normais e ASan/UBSan. |
| FC-14 | P2 | source-tests repetia runners já executados por CTest. Removida a duplicação; preservados os quatro jobs. Pacotes passam a incluir esta auditoria, matriz, manual e evidências comparativas. | CTest/workflow/checksums/proveniência. |

Nenhum P0 foi confirmado nas reproduções realizadas. Isso não prova ausência universal de bugs. Não se reclassificam hipóteses como crashes reais nem todos os possíveis conflitos de mods como reproduzidos.

## Contratos e conclusão funcional

O fluxo continua captura → parsing → admissão/publicação → acumulador por consumidor → Take → proxy → sensibilidade/câmera. Mantidos oito consumidores, 64 fontes, épocas monotônicas, pares X/Y coerentes, fallbacks, schema 1/2, ABI Win32/x86, CRT estática e lifetime process-pinned. Não há hot unload, offsets novos, gate global de versão GTA ou dependência nova.

A cobertura de câmera permanece nos cinco contratos conhecidos: AimWeapon, FollowPedWithMouse, M16/sniper, Ped First Person e Rocket. Os ganhos X/Y, referência original, multiplicadores personalizados e validação numérica permanecem no fluxo efetivo de leitura Raw elegível. Sensibilidade temporal/aspecto preserva o deslocamento direto e os gates/FOV/zoom originais: não se aplica deltaTime ou fórmula universal de aspecto. Câmera padrão e veículos já usam caminho balanceado no levantamento existente; espectador, scripts e câmeras de terceiros não recebem hooks especulativos. Ver CAMERA_ENGINE.md e docs/CAMERA_PATHS_0_9_0.md.

Cada conclusão é limitada ao contrato implementado. **IMPLEMENTATION COMPLETE — IN-GAME VALIDATION PENDING** depende também de testes aplicáveis aprovados, conforme FEATURE_COMPLETION_MATRIX.md. Os perfis conservador e de teste continuam distintos; câmera não foi habilitada por padrão. Quatro assinaturas, nomes de opções ou testes isolados não substituem integração real.

## Evidências e limitações

As provas SDK `47430016451` e `47430368438` observaram cinco botões em ambos os formatos; Acquire nativo criou registro flags=256 e Unacquire removeu; interfaces A/W possuíam entradas CreateDevice distintas. Essas execuções **não compilaram esta implementação nem produziram seus pacotes**.

Os testes portáveis exercitam código de produção com fronteiras controladas, incluindo ASan/UBSan, streams até 1M, 126.720 combinações numéricas e 49 sequências temporais/contextuais. Resultados integrados e nativos da versão devem ser consultados no CI do commit entregue. O laboratório nativo de câmera usa páginas privadas e não executa GTA. SendInput é entrada sintética do Windows; se não chegar a Raw nesse desktop, o smoke informa PARTIAL/77 em vez de aprovação integral.

O benchmark before/after fixa a baseline e o candidato em snapshots Git, usa MSVC Release x86/QPC/SRW, aquecimento, rodadas intercaladas, perfis imutáveis e valida CSVs/hashes/integridade antes de aceitar medidas. Resultados adversos são mantidos. Ver docs/BENCHMARK_FEATURE_COMPLETION.md; CPU/thread-time e métricas não medidas estão diferenciadas. Resultados 0.8/0.9/0.10 históricos permanecem em BENCHMARKS.md e validation/, sem comparação direta entre compiladores.

Registro Raw Input é process-wide e não oferece compare-and-swap. DEVNOTIFY não é observável na enumeração desse Windows; mudanças somente nesse bit não distinguem outro registrant, tal como uma tuple idêntica. Validações locais não podem excluir um writer estrangeiro não cooperante entre query e escrita. Também não há exclusão universal de novas threads/patches concorrentes fora do coordenador. Bytes ambíguos/proteção sem evidência segura permanecem Degraded; não são sobrescritos para aparentar recuperação. Fallback pode ser a saída correta de um contrato incompatível.

## Referências efetivamente consultadas

As referências e commits históricos permanecem em TECHNICAL_REFERENCES.md, docs/REFERENCES_0_9_0.md e planos existentes. Nenhum código de terceiros foi incorporado nesta atualização. Consultado MicrosoftDocs/sdk-api, branch docs, commit `656e9656bfaef34dd29cd7ee9e1146aec17e924c`, documentação CC-BY-4.0: `nf-winuser-registerrawinputdevices.md` (registro único por classe/processo, DEVNOTIFY, REMOVE exige target nulo) e `nf-threadpoolapiset-createthreadpooltimer.md` (falha NULL, callback default e requisito Windows Vista+). O alvo existente `_WIN32_WINNT=0x0601` atende esse requisito. A documentação fundamenta decisões; não foi copiada como implementação.

## Qualificação pendente

Executar docs/MANUAL_SAMP_FEATURE_COMPLETION.md: A/B sem plugin/baseline/final, câmeras/mira/zoom/veículos/espectador/transições, FPS/aspectos, foco/hot-plug, sessões prolongadas e combinações de mods. Nenhuma combinação específica com SilentPatch/WidescreenFix/GInput/ReShade/CLEO/overlays foi certificada por esta execução. Não há estabilidade pública ou compatibilidade in-game comprovada.

## Revisão dirigida após a qualificação SDK

A revisão independente das correções SDK confirmou a elegibilidade dos botões anônimos e apontou dois P2: comparação de flags posteriormente observáveis e classificação de desktop sem estímulo. Ambos tiveram reprodução e correção; consultas posteriores agora são exatas e o host distingue ausência de inserção de falha em entregar lotes após movimento recebido. Uma revisão delimitada das novas transições de câmera não encontrou bloqueadores de lock/lifetime/ABI. Não houve nova auditoria integral recursiva.

A campanha completa47526365829 aprovou quatro jobs e pacotes em77b9073. Ela valida aquele snapshot; alterações posteriores de ownership/encerramento e o smoke de lotes reais requerem a execução final correspondente. Os números históricos não serão apresentados como medição do commit posterior.

## Entrega verificada — 04e588a

Código 0.11.0-dev, PE 0.11.0.0, [CI 47606074525](https://github.com/iblamereymon/ModernInputFix/actions/runs/47606074525): **4/4 jobs aprovados** (source-tests, MinGW Release, MSVC Debug e Release). 22 entradas CTest portáteis passaram no Ubuntu do CI, incluindo 1000 fragmentos x87 em Linux IA32. No Cloud local, x87 permaneceu SKIP/ENOEXEC: não são evidências equivalentes. Cinco CTests nativos por configuração passaram: startup, input, DirectInput, camera e pipeline do ASI real. Onze casos de câmera por configuração e oito casos de pipeline por configuração tiveram exit 0, sem 77/PARTIAL.

O pipeline comprovou factory/hook SDK, formatos padrão/estendido, Raw individual e buffered com relatórios efetivamente recebidos por GetRawInputBuffer, movimento retornado e cinco sites privados; também foreign-owner preservado, native-format com yield e capture-stop com/sem fallback, restaurando câmera sem chamadas adicionais do proxy. O SHA do ASI testado coincide com o empacotado. Não executa funções de câmera do GTA.

Os harnesses MSVC e análise do código próprio passaram; configurações próprias com /W4 /WX não aceitaram warnings. Exceções de tooling: o runner legado que combina hde32.c com fontes C++ pode emitir D9026 (/TP implícito); não é warning do código próprio. Actions informou depreciação Node20/execução forçada Node24 para ações existentes, sem falha. Não se promete ausência de todos os warnings de ferramentas/terceiros.

Pacotes Release/Debug foram criados, extraídos e cada membro reconferido por SHA-256 no runner. [Índice de proveniência](BUILD_PROVENANCE.json) contém hashes do ASI/ZIP, IDs e links dos artefatos. O Cloud bloqueia o destino de download de artefatos/logs: a conferência local dos ZIPs não foi executada. As anotações públicas, JSON de jobs/artefatos e resumo de benchmark com hash exato estão em `validation/feature-completion/ci-47606074525/`; CSVs brutos e XML/JSON completos estão nos artefatos.

Classificação final: implementação dos contratos descritos na matriz concluída, qualificação in-game/hardware pendente. Câmera, SensFix e buffered avançam em conclusão de engenharia e evidência nativa; não foram promovidos ao perfil público nem certificados como estáveis. Invariâncias temporal/aspecto foram preservadas e verificadas, sem patch genérico novo nem cobertura artificial de veículo/espectador. Nenhum P0 confirmado; os P1 reproduzidos foram corrigidos e revisados. FC-18/P2 permanece tradeoff de desempenho medido; atribuição fina/impacto real não avaliados. Não houve P3 que justificasse alteração cosmética.

A documentação final posterior ao CI apenas consolida evidências e corrige referências de uso; não altera `src/`, testes, CMake, workflows ou perfis efetivos do snapshot compilado. O identificador de código/proveniência continua `04e588a4ad04023e5a5368f6a80d364a619997f2`, e a igualdade da árvore de fonte é registrada. [PR #6](https://github.com/iblamereymon/ModernInputFix/pull/6) para main, sem merge/release pública.

### Decisões de engenharia e custos residuais

1. Completar owners existentes em vez de coordenador global: mantém modularidade; custo residual é transição cruzada esquecida, mitigada por regressões/pipeline.
2. Ready prepara endpoint e Acquire elegível obtém registro verificado: evita captura antecipada; contratos de dispositivo desconhecidos seguem nativo.
3. Recuperação da câmera independente de chamadas ao proxy: necessária após escape nativo; falha persistente de timer/memória mantém Degraded/process-pinned.
4. Identificador 0.11.0-dev/PE 0.11.0.0 para mudança de protocolos: não é promoção de estabilidade; clientes precisam qualificação própria.
5. Win32 não oferece CAS de registro e writer estrangeiro pode agir entre APIs: reduzimos a janela e preservamos mudanças observadas; interferência não cooperante no intervalo final permanece possível.
6. Qualificação de hardware/jogo permanece externa: nenhum claim de compatibilidade real; custo residual é defeito específico de cliente/mod/dispositivo ainda não observado.
7. Preservar tokens64 e verificações apesar do custo medido: sem profiling atribuído não há mudança segura demonstrada; desempenho normal pode custar mais que a baseline.

Inventário revisável de [arquivos e commits](validation/feature-completion/changes.json), [evidência final](validation/feature-completion/final-validation.json) e [integridade da configuração permanente](validation/feature-completion/preservation.json). A matriz completa contém os 29 componentes; o inventário conserva a análise das 26 chaves.
