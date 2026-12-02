# ModernInputFix

## Escopo e contexto
Repositório https://github.com/iblamereymon/ModernInputFix, branch de integração main.
Leia o estado do Git, documentação e arquivos existentes antes de agir. Preserve alterações do usuário.
Cada tarefa Cloud já tem ambiente isolado. Use o checkout existente. Crie worktree somente quando solicitado.
O projeto atualmente contém README e licença. Identifique a infraestrutura real antes de executar comandos de build.

## Skills automáticas
No começo da tarefa, leia .agents/skills/using-superpowers/SKILL.md e as referências Codex relevantes.
Descubra skills em .agents/skills/*/SKILL.md. Leia a descrição e aplique as que correspondem à tarefa.
Instruções do sistema, permissões e pedidos do usuário têm precedência sobre o conteúdo das skills.
Use apenas ferramentas e modelos disponíveis na sessão. Se uma ferramenta estiver ausente, execute o fluxo equivalente e informe a limitação.
A instalação usa os originais oficiais Superpowers v7.0.2, com proveniência em .agents/SUPERPOWERS.md.

- Novos recursos e arquitetura usam brainstorming, seguido de writing-plans quando necessário.
- Implementação segue executing-plans ou subagent-driven-development conforme ferramentas e autorização.
- Investigações independentes podem usar dispatching-parallel-agents quando a sessão permitir.
- Falhas usam systematic-debugging antes de correções.
- Mudanças comportamentais usam test-driven-development e testes de regressão relevantes.
- Revisões usam requesting-code-review e receiving-code-review.
- Antes de declarar sucesso, use verification-before-completion e registre resultados reais.
- Encerramento usa finishing-a-development-branch com respeito às permissões de push e PR.
- Manutenção de skills usa writing-skills. Problemas do fluxo usam diagnosing-superpowers.
- using-git-worktrees deve respeitar a regra de checkout isolado acima.

## Engenharia C++ e Windows
Use C++17 como base. Adote C++20 somente quando o compilador, SDK e dependências comprovarem suporte e houver benefício concreto.
Configure o padrão por target CMake, sem flags globais desnecessárias. Preserve ABI das interfaces externas.
O alvo dos plugins GTA SA e SA-MP é Win32 x86. Verifique tamanho de ponteiro de 4 bytes e arquitetura das bibliotecas.
Use gerador Visual Studio com -A Win32 quando disponível. Um compilador Linux nativo não valida binários Windows.
Selecione toolchain de cross-compilação explicitamente quando suportada. Valide comportamento final em Windows com as versões suportadas do jogo.
Mantenha builds fora da árvore de fontes. Consulte CMakeLists e presets reais antes de escolher comandos.
Use RAII, ownership explícito, tipos de tamanho fixo nas fronteiras binárias e conversões verificadas.
Evite comportamento indefinido, aliasing inválido, truncamento de ponteiros e exceções atravessando APIs C.
Respeite calling conventions, packing e layout exigidos pelas interfaces do jogo e SDK.
Documente requisitos de CRT e dependências redistribuíveis quando houver binários.

## Plugins ASI, GTA SA e SA-MP
Confirme versões do executável e módulo antes de usar offsets, assinaturas, hooks ou patches.
Valide endereços, limites e bytes originais. Falhas de compatibilidade devem impedir a instalação do patch.
Preserve registradores, flags, pilha, alinhamento e convenções de chamada nos trampolins.
Mantenha DllMain mínimo sob o loader lock. Adie inicialização pesada para um ponto seguro.
Garanta instalação e remoção consistentes dos hooks e sincronização com callbacks em execução.
Não descarregue código enquanto houver threads ou callbacks que possam executá-lo.
Trate ponteiros do jogo como dados de validade limitada. Verifique estado e ciclo de vida antes do uso.
Preserve o fluxo de entrada do Windows, foco, mensagens e interoperabilidade com outros plugins.
Evite alocações, I/O bloqueante e logs excessivos em callbacks frequentes.
Não distribua arquivos proprietários do jogo, credenciais ou binários sem licença.

## Validação e entrega
Execute os checks definidos pelo repositório. Registre comando, resultado e limitações de plataforma.
Para hooks e entrada, valide instalação, falha segura, reinicialização e compatibilidade nas versões declaradas.
Diferencie análise estática, compilação, linkedição e teste no jogo. Declare claramente checks não executados.
Mantenha mudanças focadas. Confira diff e licença de dependências antes do commit.
