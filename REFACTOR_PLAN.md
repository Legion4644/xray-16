# REFACTOR_PLAN — Port Android GLES (xray-16)

## Objetivo
Finalizar GLES 3.0 no Android, upload direto de .astc.ktx (sem conversão em CPU),
launcher APK nativo. Vulkan FORA do escopo atual.

## Bug conhecido
Animações do menu pretas (antes verdes piscando) após alterações no caminho de
formato YUV/ARGB/RGB/Alpha do render GL. Só nas animações.

## Blocos (executar UM por tarefa, nesta ordem)
- [ ] B1: Isolar backend GLES 3.0 do GL desktop; remover D3D9 e extensões inexistentes no GLES.
- [ ] B2: Centralizar mapeamento de formato de textura; resolver bug das animações pretas.
- [ ] B3: Upload direto de .astc.ktx (conversão .dds->.astc.ktx só offline, nunca em runtime).
- [ ] B4: LauncherActivity nativa (config + barra de preparo + botão PLAY + config.json).
  - [x] B4 Fase 1: esqueleto do Launcher (LauncherActivity + activity_launcher.xml, título "XRay Android Port", botão JOGAR inicia XRayActivity, botão Configurações placeholder; intent-filter LAUNCHER movido para LauncherActivity).
- [ ] B5: Remover lixo de código PC que não serve ao mobile.

## Regras obrigatórias
- Um bloco por tarefa. Nunca dois blocos juntos.
- Build Android do GitHub Actions VERDE antes de cada commit.
- Não remover funcionalidade existente.
- Commits pequenos e descritivos.
- Ao terminar cada bloco: marcar [x] no checklist e commitar o REFACTOR_PLAN.md junto.

## Estado atual
Nenhum bloco iniciado. Branch limpa, .bak ignorados via .gitignore.
