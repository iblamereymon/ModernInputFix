# Feature status — 0.8.0-dev

A revisão atual está em [FINAL_REVIEW_PT-BR](../FINAL_REVIEW_PT-BR.md); a cobertura detalhada está em [CAMERA_ENGINE](../CAMERA_ENGINE.md).

| Feature | Estado |
|---|---|
| SensFix | Cinco pontos com modelos por rotina, contratos ordenados, células e transações. Aim/follow legado 0,625; ped/rocket 0,75; M16 1. Experimental sem validação Windows/GTA |
| Frame independence | Cinco caminhos diretos naturalmente invariantes em contexto equivalente; captura/consumo testados com FPS variável. Sem patch global/INI artificial |
| Aspect sensitivity | Cinco caminhos diretos sem aspect no ganho; FOV base/render diferenciados. Sem compensação especulativa |
| Buffered Raw Input | Refinado: QPC redundante no cap removido e perda potencial de lote inválido registrada sempre. Mecanismos anteriores preservados |
| Overhead | Fast path e cache refinados; duas campanhas sintéticas de cinco rodadas, incluindo alternância multi-device. Ganhos nativos não medidos |
| Câmera padrão/veículos | Mouse direto já equilibrado; não modificado. Multiplicadores personalizados não abrangem esses pontos não redirecionados |
| Diagnóstico pós-câmera | Não implementado sem fronteira segura. Trace é entrega DirectInput e não prova ganho observado |
| Certificação de compatibilidade/estabilidade nativa | Não executada; procedimento fornecido |
