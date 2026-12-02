# Integração ModernInputFix 0.8.0-dev

Escopo aprovado pelo responsável em 2026-12-02. Integrar o ZIP completo 0.8.0-dev ao checkout definitivo, preservar arquitetura e comportamento e validar compilação Windows/MSVC x86 pelo workflow existente. Publicar branch e PR para main, sem merge.

## Decisões aprovadas
- Importar fontes e dependências diretamente do ZIP SHA-256 b5eaf577a0ff01bbeccd38e83e91d7da4b9c4d8f9d82f51ff62807c248776e78. Nenhuma reconstrução a partir de versão anterior.
- Preservar AGENTS.md e .agents integralmente. Preservar documentos, INIs, testes e relatórios históricos.
- Excluir ASIs, executáveis ELF de benchmark, mapas de linkedição e bundle Git gerados. Manter baseline/upstream-v1.0.7.zip pois verify_baseline e CI precisam desse fixture imutável.
- Manter workflow único e permissões contents read. Adicionar CTest e pacote Windows com proveniência nova separada da proveniência histórica do ZIP.
- Separar importação, infraestrutura e correções. Somente corrigir defeitos demonstrados, usando investigação e regressão.
- Não iniciar 0.9.0-dev nem introduzir guardas restritivas de versão do GTA.

## Premissas e limites
Preservar desempenho e contratos existentes. Os smokes executam em Windows isolado. Testes de host são evidência complementar. A execução dentro de GTA SA, SA-MP e open.mp requer instalação real e continua como gate independente. Nenhuma credencial vai para o Git. A manutenção ocorre pelo repositório e workflow existente.
