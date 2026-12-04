# ModernInputFix Feature Completion — desenho e registro de decisões

## Entendimento e autorização

Baseline: main371d4e9184c4f2d8c7553a9d300251542466639e,0.10.0-dev. Inventário5d4630b:29componentes/26chaves. Em2026-12-04 o usuário confirmou o entendimento, autorizou decisões arquiteturais/implementação/validação e delegou a revisão de alto risco a quatro agentes independentes em substituição à skill ausente. Essa autorização permanece válida; decisões rotineiras dentro dos contratos aprovados não exigem nova confirmação. A revisão abaixo valida o desenho antes de alterações de produção.

## Alternativas consideradas

1. **Recomendada: completar os owners existentes.** Registro/épocas continuam no capturador, lifetime COM no proxy, patches/certificados no módulo de câmera e writer nos diagnósticos. Estados/falhas são explícitos nas fronteiras. Corrigir causas verificadas e adicionar somente interfaces pequenas necessárias à recuperação. Menor alteração de contratos e melhor rastreabilidade das regressões.
2. **Coordenador global novo de Input Engine.** Um serviço concentraria lease de registro, dispositivos, proxy, câmera, clip e diagnósticos. Facilitaria política global, mas duplicaria temporariamente responsabilidades, exigiria migrar os caminhos corretos e ampliaria o risco/largura de revisão. Sem evidência de benefício que justifique essa troca nesta etapa.

A opção1 segue a preservação da arquitetura explicitamente aprovada. A versão permanece dev; o identificador será fixado após o impacto dos achados reproduzidos, antes do build final.

## Contratos de captura/registro

- Registro Raw Input é process-wide e não possui compare-and-swap Win32. Não sobrescrever owner estrangeiro desconhecido no startup nem remover um registro que deixou de ser próprio. Falhas de enumeração/registro precisam chegar ao estado de captura e ao resultado de Acquire, não só ao log.
- Qualificar nativamente o registro presente antes/depois de CreateDevice e os formatos/caps reais. Não deduzir ativação Raw do HRESULT de SetDataFormat.
- Oito slots/64fontes permanecem. A captura possui PhysicalDevices; resets/reconciliações de lacunas não podem escrever esse objeto a partir da thread do jogo. A transição de registro deve sinalizar uma nova geração, consumida pela thread proprietária antes de publicar dados novos.
- Preservar a época global de admissão e consumidores independentes. Relatório já retirado da API não deve ganhar época nova por pausar antes da emissão; definir e testar fronteira antes da operação de captura. Eventos ainda na fila OS continuam sem histórico de foco/época físico fornecido pelo plugin.
- Lote inválido consumido não publica prefixo nem é reprocessado. Buffered/unbuffered não podem consumir o mesmo evento. Hot-plug/controle não deve ser reordenado com base em suposição de mocks; qualificar a fila nativa ou registrar limite específico.

## Contratos da câmera

- Manter os cinco pontos comprovados. Não adicionar offsets/hooks para preencher cobertura; câmera padrão/veículos já equilibrados e espectador desconhecido preservam caminho nativo.
- Instalação e retirada precisam comprovar geometria local da instrução sob coordenação, além de opcode+DWORD. Bytes estrangeiros/ambíguos permanecem intactos e células referenciadas permanecem vivas.
- Rollback, restauração de proteção e ownership são eixos distintos. Falha de rollback não vira conflito limpo só porque não restou palavra exatamente after. O estado deve permanecer degradado até remoção certificada, sem inventar reparo sobre bytes de terceiros.
- Certificados continuam comparando bytes exatos e dependências frescas, nunca um hash probabilístico/cache de leitura. Retirada/rebuild/falha invalida; observação incompleta não é certificada.
- Handover nativo não pode abandonar silenciosamente uma retirada transitoriamente impedida. Recuperação deve ser limitada por tentativa/cadência e barata quando não há trabalho pendente, sem hot unload, espera no caminho comum ou escrita sem ownership.
- SensFix mantém direção, referências do jogo, precisão float final e razões por rotina. Frame/aspect dependem da semântica direta comprovada; nenhuma fórmula global por FPS/aspect será acrescentada sem reprodução de erro.

## Contratos de lifecycle, configurações e diagnósticos

- Ready de startup, registro efetivo, consumidor adquirido e estado de worker são conceitos distintos. Falhas posteriores ao Ready devem ficar visíveis antes de reads afirmarem captura saudável.
- Saída/falha de worker libera clip ainda próprio e recursos/callbacks pertinentes, preservando clip externo. Proxies, callbacks e hooks bem-sucedidos mantêm lifetime process-pinned; não há hot unload.
- Contratos ABI/formatos devem ser verificados com DInput nativo. Aliases A/W/exports encaminhados e LPVOID não autorizam cast/ownership por suposição. Quando não houver prova, preservar nativo/desativação seletiva.
- Settings permanecem imutáveis e schema1/2 compatível. Dependências entre Raw e sensibilidade, opções ligadas/desligadas e estados observáveis serão coerentes; nenhum toggle será promovido por testes sintéticos somente.
- Diagnósticos opcionais precisam de política coerente de coleta/saída e desligamento efetivo após falha/cap do writer. Sem arquivo/log bloqueante no hot path. Histogramas devem indicar saturação e usar um endpoint temporal coerente por consumo.

## Verificação e qualificação

Regressões RED→GREEN por causa; reprodução que não falhar não será chamada de bug. Novos testes devem exercer produção, deixando mocks somente nas fronteiras indispensáveis. Acrescentar laboratório Windows para startup/registro/capture shutdown/proxy adquirido e ampliar o laboratório de câmera com falhas recuperáveis e instruções estrangeiras. Pipeline nativo de software não será apresentado como hardware ou jogo.

Preservar quatro jobs; remover só repetição comprovada do mesmo runner no source-tests. Compilar MSVC Win32 Debug/Release e MinGW Release, CTest/harnesses/PE/adversarial/empacotamento. Comparar371d4e9 versus árvore final com mesmo fixture/flags/VM e QPC/SRW reais, expondo fronteiras simuladas e métricas não avaliáveis.

Pacotes incluem ASI/INIs, licenças, README/CHANGELOG, auditoria, FEATURE_COMPLETION_MATRIX, benchmark, manual, proveniência e hashes. Dados pós-build são gerados a partir dos resultados efetivos; não embutir no pacote uma declaração antecipada de aprovação global. In-game,mods e dispositivos físicos sem execução permanecem pendentes, mesmo quando a engenharia suportada for completa.

## Registro de decisões — revisão pendente

- D1: owners existentes, sem coordenador global novo — evita refatoração sem evidência, preserva fronteiras; custo: explicitar protocolos cruzados e testar cada transição.
- D2: escrita somente com prova local, resíduo vivo/degradado quando inconclusivo — segurança acima de ativação; custo: recurso pode ficar desativado.
- D3: reafirmar admissão na fronteira de captura já retirada, distinguindo fila OS — evita reestampar bytes antigos; custo: conservadorismo pode descartar intencionalmente dados em cutover, que deve ser medido/documentado.
- D4: conclusão de engenharia exige integração/config/erro/fallback/testes, enquanto jogo/hardware são qualificação distinta — impede promoção artificial.
- D5: revisão especializada independente do desenho e Decision Log é a alternativa expressamente autorizada à skill ausente; nenhuma skill será instalada ou alterada.

## Consolidação das quatro revisões

A opção1 foi aceita sob condições de contratos incorporadas abaixo. As revisões independentes estão arquivadas em `validation/feature-completion/design/`. A decisão permanece dentro da autonomia arquitetural explicitamente autorizada; não reabre entendimento/premissas.

- Captura: Ready prepara janela/recursos, não afirma registro efetivo. Registro é adiado até Acquire elegível. `AcquireSlot()` reserva desabilitado; `bool SetConsumerEnabled(int,bool)` retorna true no enable somente com lease verificada e publicação coerente; false conserva desabilitado. Disable deve revogar independentemente de erro de yield. Registrar tuple exata própria e verificar flags+HWND antes de modificar/remover. Primeiro Acquire impedido por owner estrangeiro não precisa envenenar permanentemente o worker; perda de lease ativa invalida continuidade e tem política explícita.
- Concorrência/lifecycle: `RawStartup::BeginStop()` publica indisponibilidade antes de soltar recursos e preserva o fato durável de um Ready anterior. Sem restart pós-Ready. `OpenCaptureClipSession()/CloseCaptureClipSession()` abrem/fecham gate sob o lock de clip; fechar elimina pedidos e libera somente rect ainda próprio. Fechamento antecede destruição da janela/registro.
- Câmera: incerteza de rollback fica associada às palavras afetadas até prova positiva de bytes/geometria/flush/proteção. Prova por instrução é feita sob ThreadPause também no handover direto, sem depender do contrato matemático estar intacto. Recuperação não pode depender apenas de futuras chamadas do proxy (QI pode devolver interface nativa que escapa). O owner de câmera agenda manutenção autônoma bounded, somente quando necessário, com lifetime fixado e estados de falha explícitos; caller pode apenas dar nudge sem executar trabalho pesado no caminho comum.
- Diagnósticos: `StartDiagnostics(path,const Settings&)` resolve a política. `InputStatisticsEnabled()/LatencyStatisticsEnabled()/CameraSamplesEnabled()` consultam máscara efetiva publicada pelo writer; flags não são republicadas como Settings. Errors-only e verbose preservam escopo; L sozinho inicia writer e emite histogramas, C continua dependente de D. Falha/cap revoga coleta. Fixtures usam Start real com fronteiras arquivo/CRT controladas, não setter de estado de produção exclusivo de teste.
- Tempo/histograma: `inputclock::MicrosBetween(ticks,now)` converte intervalo sem QPC, com precisão/overflow atuais. Take usa endpoint único e publica métricas após liberar slot. Saturação de bins distinta da soma, count lower-bound e disponibilidade de média/percentis explícitas. Stubs de clock serão migrados respeitando as unidades de cada fixture.
- Integração nativa: primeiro medir tuple/caps/formatos do DInput padrão; depois carregar o ASI efetivamente compilado e provar factory→proxy→Acquire→Raw read pelos marcadores existentes. Sintéticos via APIs Windows, caso disponíveis, continuam distintos de hardware/GTA. Fallback em formato/caps não representável será comprovado, não mascarado como Raw ativo.

## Versão de entrega

Selecionada **0.11.0-dev / PE0.11.0.0** pelo impacto dos protocolos de aquisição/ownership, recuperação e diagnósticos, mantendo a fase dev. A decisão não promove estabilidade, beta ou RC e não autoriza release pública.
