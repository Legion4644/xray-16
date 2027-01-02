
## [2026-12-06] Bloco Theora-menu — VERDE (registro via comando)
FOCO (1 problema): "em qual fronteira o pixel do video_window/fundo de menu fica VERDE?"

REFUTADO (pela screenshot 09:09): hipótese "upload ausente / textura zero / alpha=0 => transparente".
  Transparente daria PRETO/invisível. O print mostra VERDE sólido em blocos + manchas MAGENTA
  => assinatura de ERRO DE COR (swizzle / YUV<->RGB / formato interno incompatível), NÃO falta de dado.
  Upload ACONTECE (logs "Theora upload #810/#1440/..."). O frame sobe; chega com canal errado.

NOVA HIPÓTESE (a testar): o frame Theora é interpretado com canal trocado em UMA das fronteiras
  CPU -> GPU -> shader (dupla conversão YUV<->RGB, R<->B, ou textura criada com internalformat
  incompatível com o upload GL_RGBA do apply_theora).

DECISÕES:
  - NÃO mexer no .ogm (íntegro: decoder entrega avgY~55, pixels válidos na CPU).
  - NÃO "corrigir" cor às cegas (gambiarra). SÓ instrumentar (âncoras de leitura).
  - Animações de fundo do menu = VÍDEO Theora (.ogm) desenhado como textura dinâmica (apply_theora).
    Painéis cinzentos ("Novaya igra"...) = texturas ESTÁTICAS normais. Verde está nos VÍDEOS.

ÂNCORAS (build de diagnóstico, só Msg(), zero mudança de comportamento):
  [COR-A] apply_theora pós-DecompressFrame, ANTES da troca BGRA->RGBA -> bytes crus do centro/px0
  [COR-B] mesma função, DEPOIS da troca                          -> a CPU corrompeu? (A!=B errado => swizzle CPU)
  [COR-C] readback FORÇADO (remover gate MenuDebug::enabled()) + glGetTexLevelParameteriv INTERNAL_FORMAT
          -> B ok mas C verde => formato interno da textura errado na criação
  [COR-D] draw/shader do menu (a localizar via rg (iv))          -> C ok mas tela verde => dupla conversão/swizzle no sampler

PIPELINE DE BUILD (você não sobe pro Actions manualmente; eu entrego FECHADO de uma vez):
  1) diff completo das âncoras  2) commit message pronta  3) comandos git literais (add/commit/push)
  4) grep único p/ extrair só [COR-*] do /sdcard/XRay/logs/*.log na volta.
  Regra: eu NÃO toco no git nem no código sem seu OK explícito.

GATE ATUAL: os 4 rg falharam por `-E` (no rg = encoding, não regex-estendida; | já é nativo) e o (i)
  ficou mudo por `2>/dev/null`. Correção = tirar -E e o 2>/dev/null. Rodar Bloco-1 -> trazer output
  -> eu monto o patch [COR-A..D] conforme (ii)/(iii)/(iv) revelarem se a âncora D entra na MESMA build.

PRÓXIMA AÇÃO: colar output do Bloco-1. Nada de tangente até a fronteira do verde fechar.

## [2026-12-06] Bloco Theora-menu — VERDE (registro via comando, pós-rg)
FOCO REFORMATADO (1 problema): "por que TODO video Theora no Android fica verde/magenta em blocos?"
  (O foco anterior 'video_window' era DISTRACAO causada por contador-global-limitado-a-5 no diag.)

REFUTADO PELO CODIGO (nao e o bug):
  - shader YUV2RGB no draw: NAO EXISTE no GLES (so comentario glSH_Texture.cpp:373). Ancora D MORRE.
  - internalformat incompativel: textura criada GL_RGBA8 + init preto-opaco (413-425) + upload GL_RGBA. BATEM.
  - swizzle BGRA->RGBA na CPU (126-134): verificado bit a bit -> bytes [R,G,B,A] corretos p/ GL_RGBA. CERTO.
  - readback=00000000: FALSO-POSITIVO (gate MenuDebug::enabled()). Sinal descartado.

NOVA HIPOTESE (causa raiz provavel): STRIDE MISMATCH no DecompressFrame.
  video_window: w=336 mas y_stride=368 (padding macroblock 23x16 vs 21x16). Buffer frame = w*h linear.
  Se DecompressFrame nao compensa y_stride ao copiar p/ buffer w*h -> linhas deslocam 32px -> lixo
  colorido EM BLOCOS = padrao do print (faixas verdes + magenta). Telemetry le com stride certo (avgY~55
  plausivel), mas o BUFFER QUE SOBE pode estar desalinhado. Explica 'todas as animacoes verdes'.

CORRECAO DE FERRAMENTA: rg (i) veio mudo pq gamedata/ NAO esta no repo; dados reais em /sdcard/XRay/gamedata.
  Regra: varredura de dados do jogo SEMPRE no caminho real, nunca em ~/xray-16/gamedata.

GATE ATUAL (leitura, SEM editar, SEM propor patch ainda):
  (A) rg DecompressFrame + tratamento de stride/pitch  <-- DECISIVO
  (B) sed 360-470 glSH_Texture.cpp (criacao/init textura video)
  (C) rg (i) CORRIGIDO em /sdcard/XRay/gamedata (mapear ogm do menu)
  (D) grep y_stride vs w/h no log (validar generalizacao: voroni/water tbem stride!=width?)
  -> com (A) eu sei se o verde nasce no stride; ai sim monto ancara [COR-STRIDE] no decompress.
  Regra mantida: NAO toco codigo/git sem OK explicito. Patch so depois do gate fechar.

PROXIMA ACAO: colar output de (A)(B)(C)(D). Nada de tangente ate 'onde o stride quebra' fechar.

## [2026-12-06] Bloco Theora-menu — VERDE (registro via comando, pós-(A)(B)(D))
REGRAS CORRIGIDAS:
  - Dados do jogo = CAMINHO VIRTUAL / .db. NAO varrer com rg em gamedata/ fisica (nao existe).
    Mapeamento ogm->menu vem do LOG (video_window/voroni_crop/water_crop/tuman/crow).
  - Animacoes de fundo do menu = VIDEO Theora (dxUISequenceVideoItem -> CTexture::apply_theora).
    Painelis cinzentos = textura ESTATICA. Verde esta nos VIDEOS.

ACHADOS (ancorados em codigo):
  - (D) y_stride = width + 32 EM TODOS os videos (336->368, 432->464, 576->608). Padding UNIVERSAL
        => explica "todas as animacoes verdes". avgY medido com stride certo => NAO prova alinhamento do RGB.
  - (B) linhas 457-460: plano1=V, plano2=U (ORDEM U/V INVERTIDA no caminho overlay). Se vazar p/ formula
        YUV->RGB do DecompressFrame => verde<->magenta EM BLOCOS (sem skew) = BATE com o print.
  - Refutados: shader YUV2RGB (nao existe GLES), internalformat (RGBA8 bate), swizzle BGRA->RGBA (certo),
        readback=0 (falso-positivo por gate MenuDebug).

HIPOTESE ATUAL (unica viva): bug na CONVERSAO YUV->RGB CPU dentro de CTheoraSurface::DecompressFrame
  (ordem U/V e/ou nao-compensacao de stride ao escrever buffer linear data). NAO e stride puro (print
  mostra blocos, nao skew); NAO e swizzle; NAO e shader.

GATE FINAL DE LEITURA (antes do patch, p/ compilar de primeira):
  sed -n '213,410p' src/xrEngine/xrTheora_Surface.cpp  -> ver formula real (variaveis, ordem U/V, stride).
  -> com isso eu entrego PACOTE UNICO: diff das ancoras [COR-UV]/[COR-STRIDE]/[COR-A]/[COR-B] + readback
     forcado + INTERNAL_FORMAT, commit message, comandos git (add/commit/push). Push dispara Actions->APK.
  Regras: NAO mexer no .ogm. NAO "corrigir" cor as cegas. NAO tocar codigo/git sem OK explicito.

PROXIMA ACAO: colar sed 213-410. Nada de tangente ate "onde o verde nasce na formula" fechar.

## [2026-12-06] Bloco Theora-menu — VERDE (registro via comando, pós-corpo DecompressFrame)
CAUSA RAIZ LOCALIZADA (na formula, na ESCOLHA DE CAMINHO):
  DecompressFrame tem 2 caminhos:
    CAMINHO 1 (!bShaderYUV2RGB || kGlesForceCpuYuv2Rgb): CPU converte YUV->RGB -> data=color_rgba(R,G,B,255). OK.
    CAMINHO 2 (else): empacota YUV CRU (common_part|y) -> espera shader yuv2rgb converter na amostragem.
  CONTRADICAO no repo:
    glSH_Texture.cpp:373 -> "GLES UI has NO YUV2RGB shader".
    xrTheora_Surface.cpp DBG-CURE-A -> "yuv2rgb.ps CONVERTE" e seta kGlesForceCpuYuv2Rgb=false.
  Com kGlesForceCpuYuv2Rgb=false, condicao vira if(!bShaderYUV2RGB):
    bShaderYUV2RGB=true  -> CAMINHO 2 -> YUV cru lido como RGB -> VERDE/MAGENTA EM BLOCOS (= o print).
    bShaderYUV2RGB=false -> CAMINHO 1 -> RGB correto.
  HIPOTESE FORTE: no Android bShaderYUV2RGB=true (herdado/desktop/mal-detectado) + sem shader GLES
    -> Caminho 2 -> verde. A "cura" DBG-CURE-A inverteu na direcao errada p/ GLES (possivel regressao).

DESCARTADO POR MATEMATICA (nao e o bug):
  - STRIDE: com _width=0 (apply_theora chama DecompressFrame(...,0,pos)), AMBOS os caminhos avancam
    width por linha / 2*width por par -> buffer linear exato. Stride compensado. Print = blocos, nao skew.
  - formula BT.601 do Caminho 1: correta. swizzle BGRA->RGBA do apply_theora: correta (verificado antes).
  - internalformat RGBA8: bate com upload. readback=0: falso-positivo (gate MenuDebug).

DECISAO DE METODO: se (1)(2)(3)(4) confirmarem "Caminho 2 sem shader", o FIX e 1 linha/1 define
  (forcar Caminho 1 no Android = kGlesForceCpuYuv2Rgb=true OU bShaderYUV2RGB=false no GLES).
  LIMPO, NATIVO, SEM GAMBIARRA, SEM build de ancoras. Alinha com "solucoes nativas, sem traducao".

GATE ATUAL (leitura, SEM editar, SEM build):
  (1) grep bShaderYUV2RGB/kGlesForceCpuYuv2Rgb no LOG runtime  <- decide o caminho
  (2) rg bShaderYUV2RGB em src (atribuicao)
  (3) rg yuv2rgb em src + *.ps/*.glsl/*.hlsl (shader existe no GLES?)
  (4) rg kGlesForceCpuYuv2Rgb na bak_cureA (valor antes da inversao = prova regressao?)
  -> com (1)-(4) eu FECHO a causa raiz sem nenhuma ancora. Ai proponho o fix de 1 linha + peco OK.

PROXIMA ACAO: colar output (1)(2)(3)(4). Foco unico: "qual caminho roda e por que o shader nao ta la".

## [2026-12-06] Bloco Theora-menu — VERDE (registro via comando, CAUSA RAIZ FECHADA por logica)
LIÇÃO METODOLÓGICA (output provou o medo do usuario):
  LOG ls-t = (bShaderYUV2RGB=1, kGlesForceCpuYuv2Rgb=1)  -> Caminho 1 (correto)
  CODIGO ATUAL working tree = (..., kGlesForceCpuYuv2Rgb=0) -> Caminho 2 (verde)
  => LOG e CODIGO SAO DE BUILDS DIFERENTES (DESSINCRONIA). Ancora no codigo atual comparada
     com log antigo mediria CAMINHOS OPOSTOS => verde passaria despercebido. EXATAMENTE o risco
     que o usuario apontou. REGRA PERMANENTE: log so vale se vier do MESMO build/commit que o
     codigo instrumentado; log deve carregar hash do commit.

CAUSA RAIZ (deterministica, sem ancora, sem readback, sem .ogm):
  Android: bShaderYUV2RGB=1 (default linha 23 vence). Codigo atual setou kGlesForceCpuYuv2Rgb=FALSE
  (linha 224) com justificativa ERRADA "yuv2rgb.ps CONVERTE". Condicao 260 (!1||0)=false -> CAMINHO 2
  -> empacota YUV CRU esperando shader yuv2rgb. MAS GLES mobile NAO TEM esse shader (glSH_Texture:373
  + android_gles_renderer:998 HWSupportsShaderYUV2RGB=false; yuv2rgb so existe no desktop rgl_shaders).
  -> YUV cru amostrado como RGB -> VERDE/MAGENTA EM BLOCOS (= o print). NAO e stride (matematica:
  _width=0 -> ambos caminhos alinham), NAO e swizzle (verificado), NAO e alpha, NAO e .ogm.
  REGRESSÃO: bak_cureA linha 223 tinha =true (Android força CPU = correto); trocar p/ false foi o bug.

FIX (1 linha, nativo, imune a ambiguidade de bShaderYUV2RGB):
  xrTheora_Surface.cpp linha 224 (branch __ANDROID__): kGlesForceCpuYuv2Rgb false -> true.
  Com =true, (!b||true)=true SEMPRE -> Caminho 1 (CPU converte) no Android, independente de b.
  Desktop (linha 226) fica false intocado (shader PC_GL existe lá). Zero comportamento extra.

VALIDACAO SEM DESSINCRONIA: rebuild limpo do commit c/ fix; log carrega hash; checar NO MESMO log
  kGlesForceCpuYuv2Rgb=1 E tela sem verde. Telemetria de caminho (linha 232) JA EXISTE -> sem ancora nova.

STATUS: aguardando OK do usuario p/ APLICAR o diff de 1 linha (ele prefere git/build manuais ->
  eu dou os comandos git p/ ele colar; eu NAO faço push). Regras mantidas: no .ogm, no cor as cegas,
  no git sem OK.

## [2026-12-06] Bloco Theora-menu — VERDE (registro via comando, MINHA TESE ANTERIOR REFUTADA PELO USUARIO)
ERRO MEU ASSUMIDO: propus fix "kGlesForceCpuYuv2Rgb=true" como causa raiz fechada por logica.
  REFUTADO por 2 evidencias do usuario:
   (1) true JA foi testado no passado e o menu continuou verde => forcar Caminho 1 (CPU) NAO resolve.
   (2) o teste fisico do usuario mexeu em /sdcard/XRay/gamedata/shaders/gl/yuv2rgb.ps e MUDOU a tela
       => o shader yuv2rgb.ps RODA no Android e controla a cor. Logo bShaderYUV2RGB=1 e VERDADEIRO no
       runtime; Caminho 2 (YUV cru) + shader na GPU e o caminho ativo. O verde nasce NO SHADER, nao no C++.
  Lição: NUNCA fechar causa raiz por logica ignorando historico de testes fisicos do usuario.

NOVA DIRECAO (empirica, metodo do usuario = teste fisico + cruzar dados, SEM build/SEM git):
  ALVO = matematica de conversao dentro de yuv2rgb.ps (coeficientes R/G/B e ordem U/V e swizzle .bgr).
  Evidencia parcial do teste alpha: verde em BLOCOS coesos (nao skew) => troca de canal/coeficiente no
  shader, nao stride. Mudar alpha nao trouxe o video => nao e so alpha. Swizzle .bgr permaneceu e verde
  persistiu => suspeita forte de U<->V e/ou R<->B errado no shader.

GATE ATUAL (leitura pura, zero edicao):
  cat yuv2rgb.ps ATUAL + ls backups + diff com original. -> eu leio a conversao real.
  DEPOIS: desenho micro-testes fisicos no shader (1 hipotese cada: U<->V, .bgr<->.rgb, coef G),
  cada um com rollback de 1 comando; usuario me diz "verde virou X" -> cruzamos dados -> culpado.

GIT/BUILD: diagnostico 100% runtime agora. Quando (e so quando) tiver correcao real do shader, ensino
  subir pro GitHub Actions em 3 comandos colados, 1 linha de explicacao cada, no ritmo do usuario.
  Regras mantidas: no .ogm, no cor as cegas, no git sem OK, log so vale se do MESMO build.

PROXIMA ACAO: colar cat/ls/diff do yuv2rgb.ps. Foco unico: "qual linha do shader converte errado".

## [2026-12-06] Bloco Theora-menu — VERDE (registro via comando, leitura do yuv2rgb.ps)
NAO FECHADO POR LOGICA (regra apos meu erro anterior). Leitura do shader gerou HIPOTESE + SONDA fisica.
EMPACOTAMENTO C++ Caminho2 (bShaderYUV2RGB=1 roda no Android): bytes LE [v,u,Y,255] + upload GL_RGBA
  => t.r=V, t.g=U, t.b=Y, t.a=255. Mapeamento correto teorico: Y=t.b, U=t.g, V=t.r (sem swizzle/negacao).
COMPARACAO:
  original(.bgr): Y=t.r=V (ERRADO), U=t.g (ok), V=t.b=Y (ERRADO) => Y<->V trocados.
  mode28 atual:   Y=t.r=V (err), U=1-t.b=1-Y (err), V=1-t.g=1-U (err) => tudo errado+negado.
HIPOTESE: verde persiste porque NENHUM estado poe luma no canal certo; original ja nascia Y<->V invertido;
  mode28 piorou. Consistente com print (blocos coesos, nao skew) e com "mexer no shader muda a tela".
INCERTEZA QUE IMPEDE FECHAR: endianness / common.h / tex2D podem mudar o vec4. So sonda fisica elimina.
SONDAS (1 pergunta binaria cada, metodo do usuario, rollback 1 cmd):
  PROBE-1 Y-only grayscale (Y=t.b): cena P&B reconhecivel => confirma t.b=luma; lixo => recalibra p/ t.r/t.g.
  PROBE-2 U-only (U=t.g). PROBE-3 V-only (V=t.r). Shader final = composicao dos 3 confirmados, NAO chute.
STATUS: aguardando print da PROBE-1. Git/Actions SO depois dos 3 canais travados.
Regras: no .ogm, no cor as cegas, no git sem OK, log so vale do MESMO build, NAO fechar causa por logica.

## [2026-12-06] Bloco Theora-menu — VERDE (registro via comando, JOGO PAROU DE ABRIR apos rollback)
ERRO MEU ASSUMIDO (rollback): mandei restaurar bak_lab_original (shader antigo .bgr), mas o estado que
  ABRIA era o mode28 salvo em .bak_probe1_*. Restaurar o original + limpar cache pode ter feito o boot
  de shaders/launcher falhar. VERDE ADIADO; problema UNICO agora = "fazer o jogo abrir de novo".
RECUPERACAO SEGURA: restaurar .bak_probe1_* (mode28, empiricamente abre) + limpar shaders_cache_oxr.
HIPOTESE ALTERNATIVA (se mode28 nao abrir): launcher valida manifesto/checksum do cache; apagar cache
  quebrou validacao -> NAO apagar mais nada, ler log (Passo1-a) e tratar manifesto via fluxo do launcher.
GATE ATUAL (leitura): Passo1 (a)log boot (b)md5 shader vs backups (c)listar backups (d)manifesto/cache.
  -> (a) decide: erro de shader => Passo2 (mode28); erro de manifesto => tratar integridade sem chute.
Regras: no .ogm, no cor as cegas, no git sem OK, log so vale do MESMO build, NAO fechar causa por logica,
  NAO apagar cache/manifesto sem ver o log. Um problema por vez: abrir o jogo PRIMEIRO, verde DEPOIS.

## [2026-12-06] Bloco Theora-menu — VERDE (registro via comando, JOGO NAO ABRE = boot do launcher)
LOG COLADO = STALE (sessao que ABRIU): yuv2rgb compilou (program=163), engine chegou em CHW::Present,
  SEM fatal/abort/crash no grep. DBG-P2 agora FUNCIONA e GPU==CPU pixel a pixel => upload OK; verde e a
  CONVERSAO dentro do yuv2rgb.ps (lab_original .bgr poe luma/croma em canal errado). ADIADO.
TRAVAMENTO REAL (hipotese, a confirmar por (1)): cache shaders_cache_oxr VAZIO (apagado no meu rollback
  errado) + launcher valida integridade/manifesto => boot do launcher morre ANTES do engine logar.
MEU ERRO DE ROLLBACK: restaurei lab_original (md5 f3ad954b) EM VEZ do mode28 (bak_probe1, md5 12f37948,
  baseline que abre) E apaguei cache. Troquei 2 variaveis de uma vez. NAO repetir.
PLANO 1-VARIAVEL:
  (1) ls -lt logs + stat engine_early -> tem log fresco de hoje? se NAO, boot morreu no launcher.
  (2) find backups de shaders_cache/manifesto shader em _audit -> destravar integridade por cp, sem adivinhar.
  (4) sintoma exato do usuario (preta/gira/crash dialog/nada).
  PASSO A: cp bak_probe1 -> yuv2rgb.ps (mode28), NAO apagar cache. Abre? sim=>culpado era lab_original.
           nao=>culpado cache/integridade, shader inocente no travamento.
  PASSO B: so com (2). restaurar backup de cache/manifesto OU deixar launcher regenerar (watchdog?).
VERDE: volta a ser foco SO depois de abrir. Evidencia nova a favor do shader: GPU==CPU no DBG-P2.
Regras: no .ogm, no cor as cegas, no git sem OK, log so vale do MESMO build, NAO fechar causa por logica,
  NAO apagar cache/manifesto sem ver log, ISOLAR 1 variavel por teste.

## [2026-12-05] Bloco Theora-menu — VERDE (registro via comando, CORRECAO DE DATA + refutacao)
ERRO MEU ASSUMIDO: usei relógio de contexto (6/dez) e tratei o log de 21:03 como "ontem", montando a
  hipótese "launcher mata antes do nativo logar". REFUTADO: para o dispositivo do usuario HOJE = 5/dez,
  e 21:03 É a sessão atual. O nativo LOGOU (engine_early 139KB + openxray 34KB, chegou no Present).
  Logo nao ha bloqueio antes do engine. REGRA: clock do DISPOSITIVO manda, nao meu contexto.
PROBLEMA RECALIBRADO: 21:03 = engine abriu, renderizou, e fez t_shutdown LIMPO sem tela útil. NAO é
  crash, NAO é segfault, NAO é hang com fatal. É ENCERRAMENTO GRACIOSO disparado FORA do engine.
  Por isso nenhum grep fatal/abort/crash achou nada: nao ha crash para achar.
HIPOTESES (a testar, NAO fechadas): (1) watchdog/ANR do Android matando o app (SIGKILL/ANR nao caem no
  native_crash nem no stdout; aparecem no logcat do sistema / /data/anr). Gatilho suspeito = eu apaguei
  shaders_cache_oxr -> boot compila on-demand -> estoura tempo-limite. MAS 21:03 compilou yuv2rgb e chegou
  no Present, entao se for watchdog, disparou DEPOIS do 1o frame (muda a historia). (2) launcher (Java)
  chamando destroy()/finish() apos validacao/timeout interno.
DADO ESTRANHO (anoto, nao explico): 20:53 kGlesForceCpuYuv2Rgb=1 vs 21:03 =0, sem rebuild C++ aparente
  => dessincronia build/log (um dos dois logs nao veio do build que se acha). Log so vale casado c/ build.
SEQUENCIA 5/dez: 20:52 native_crash (SIGTRAP assert SelectRenderer, morreu no boot renderer); 20:53 ABRIU
  (verde, landscape 1600x720, =1); 21:03 abriu+fechou (t_shutdown, portrait 720x1600, DBG-P6 muitos 0,0,0, =0).
GATE ATUAL (leitura, zero edicao): (K) find -newermt 21:04 (houve tentativa depois?); (I) ls -la logs
  (o 20:53 foi sobrescrito/rotacionado? comparar fim das duas sessoes) + 40 linhas antes do t_shutdown
  de 21:03; (J) procurar logcat/ANR/traces salvos (/data/anr se root; adb logcat -b crash/system se tiver);
  (H2) rg flags skip-verify/regen/watchdog/destroy/finish no launcher.
PERGUNTA SINTOMA (1 frase): (a) menu verde 1-2s e fecha sozinho => watchdog/destroy; (b) tela preta congela
  => hang; (c) gira e volta pro launcher sem tela => abort cedo; (d) nada.
REGRAS: no apagar cache, no restaurar lab_original, no git/Actions agora, no .ogm/C++/shader, no fechar
  causa por logica, 1 problema por vez = ABRIR. VERDE adiado (DBG-P2 20:53 GPU==CPU; clearColor amarelo-verde
  = pista futura do yuv2rgb.ps) so depois de abrir.

## [2026-12-05] Bloco Theora-menu — VERDE (registro via comando, CACHE REFUTADO PELA 2a VEZ pelo dado do usuario)
DADO DO USUARIO (teste da manha): o cmd do mode28 GRAVA mode28 + APAGA shaders_cache_oxr no mesmo bloco,
  e o jogo ABRIU (magenta, print 10:56). Estado atual (Passo A) = .ps mode28 (md5 12f37948, byte-a-byte
  igual ao heredoc da manha) + cache vazio. = MESMO ESTADO da manha que abria. LOGO cache vazio NAO e o
  gate (refutado 2a vez) e os arquivos que EU toquei NAO explicam o nao-abrir agora.
IMPLICACAO: causa migrou p/ FORA dos meus toques = runtime do sistema (memoria/processo residindo/lock)
  OU arquivo que nunca abordei. Casa c/ (K) vazio + "nao da fatal error" = morte silenciosa externa
  (SIGKILL/ANR) que nao passa pelo handler de crash do engine.
(B1/C2): launcher = SDLActivity PADRAO do SDL (backtrace Java_org_libsdl_app_SDLActivity_nativeRunMain;
  nenhum .kt/.java do launcher no repo). NAO ha gate de manifesto em Java. Abort = assert C++ (20:52
  SIGTRAP SelectRenderer) OU SIGKILL/ANR externo (agora, sem native_crash novo => pende p/ externo).
TESTE 1-VARIAVEL (sem tocar arquivo): fechar Termux+apps pesados (RAM) > Config>Apps>[jogo]>Forcar parada
  (so mata processo, nao apaga dados/cache disco) > reabrir > SINTOMA visual (a tela-some/b preta-congela/
  c gira-volta-launcher/d nada). Abriu=>era runtime; nao abriu=>(C3)/(C4) dizem processo preso ou RAM.
GATE ATUAL (leitura): (C1) cat AndroidManifest (package/activity/processes/persistent/hwAccel);
  (C2) find .kt/.java do launcher (confirma SDLActivity padrao); (C3) ps grep xray/sdl (processo residindo?);
  (C4) /proc/meminfo + free (hipotese LMK). + PERGUNTA SINTOMA (ainda sem resposta do usuario).
REGRAS: no apagar cache, no restaurar lab_original, no shader/.ogm/C++, no git/Actions agora (build nao
  destrava boot: SDLActivity padrao + morte runtime => APK novo morto igual), no fechar causa por logica,
  no usar timestamp como prova, 1 problema por vez = ABRIR. Clock do DISPOSITIVO manda (5/dez).
VERDE (adiado, tese do usuario confirmada): magenta(10:56 mode28) + verde(lab/mode28) = yuv2rgb.ps controla
  a cor; DBG-P2 20:53 GPU==CPU (upload OK). Foco verde SO depois de abrir.

## [2026-12-05] Bloco Theora-menu — VERDE (registro via comando, HIPOTESE LAUNCHER MORTA + virada p/ PERMISSAO)
USUARIO CORRIGE (fatos do estado ATUAL, nao da visao do projeto): "nao pre-compila shaders, nao e launcher
  de fato, e build que abre o jogo direto; shaders GL gerados pelo termux; estao em gamedata". Logo minha
  hipotese "pipeline/manifesto do launcher dessincronizado" esta MORTA. REGRA: estado atual descrito pelo
  usuario manda, nao a memoria de futuro do projeto (launcher que FARÁ pré-compilação).
CAUSAS RESTANTES de abort silencioso (estado arquivos == manha, RAM descartada, sem launcher gate):
  (#1, MAIS FORTE) permissao MANAGE_EXTERNAL_STORAGE do XRay revogada/resetada => app nao le /sdcard/XRay
     => abort antes do nativo => (K) vazio + sem fatal + "de manha abria". INDEPENDENTE do Termux (permissoes
     separadas; meu cat/find no Termux NAO garante acesso do XRay).
  (#2) algo no XRayActivity.java (unico onCreate custom) com finish()/return silencioso dependente de estado.
  (#3) binario de shader em gamedata/shaders/gl gerado via termux (glslangValidator?) corrompido por mim —
     so importa se o engine CARREGA binario em vez de compilar do .ps (log mostrava SHADERCOMPILED runtime).
GATE ATUAL (leitura, zero apagar/rebuild/git): (D1) cat XRayActivity.java inteiro + grep permission/
  MANAGE_EXTERNAL/getExternal/finish/return/onCreate/nativeRunMain; (D4) ls gamedata/shaders/gl + find
  binarios .spv/.glb/.bin/.compiled/.cache + md5 yuv2rgb.ps (confirma mode28).
PERGUNTAS USUARIO (sem comando): (1) Config>Apps>XRay>Permissoes: "Todos os arquivos"/MANAGE_EXTERNAL
  CONCEDIDO? (decide #1); (2) SINTOMA a/b/c/d: (c) gira-e-volta-sem-tela = abort antes do nativo (casa #1/#2).
"CRIAR NOVOS SHADERS GL": so destrava se (D4) mostrar binario corrompido; se so fonte .ps/.vs, boot NAO
  depende de binario e a ideia nao destrava. Respondo depois do (D4), sem chute.
REGRAS: no apagar nada antes de D1/D4+permissao, no restaurar lab_original, no shader/.ogm/C++, no git/
  Actions agora, no fechar causa por logica, no usar timestamp como prova, 1 problema por vez = ABRIR.
  Clock do DISPOSITIVO manda (5/dez). VERDE adiado (yuv2rgb.ps controla a cor; DBG-P2 GPU==CPU upload OK).

## [2026-12-06] DESASTRE OPERACIONAL MEU + ROLLBACK (registro via comando)
ERRO MEU (assumido): no "Passo 2" ordenei mv "$GL" -> .corrupted ANTES de validar o git archive; /tmp e
  read-only no Termux => archive/tar falharam, $SRC inexistente, cp -a falhou, MAS o mv ja tinha movido o
  gl/. Resultado: gl/ sumiu (contagem 0). Causa: usei mv (nao cp) e /tmp (nao existe gravavel) e nao
  validei antes de mover. REVERSIVEL porque mv preserva: backup .corrupted_20261206_000824 intacto.
ROLLBACK FIEL (1 mv, sem /tmp, sem git): mv gl.corrupted_... -> gl. VALIDAR: md5 yuv2rgb.ps == 12f37948
  (mode28, estado pre-erro) + contagens + shared/iostructs presentes. NAO usar git archive agora (traria
  commit, perderia mode28 e misturaria variaveis no incendio). git archive fica como OPCAO futura consciente.
RESPOSTA CONCEITUAL (pergunta legitima do usuario "por que pasta gl em disco?"): shaders = codigo de GPU do
  jogo em HLSL (DX). Winlator roda OpenXRay WINDOWS (backend DX, consome HLSL/bytecode dos .db, emulado) =>
  nao precisa pasta gl. Port Android usa backend GLES (xrRenderGL): GLES nao fala HLSL, fala GLSL ES; o port
  traduz HLSL->GLSL EM RUNTIME a partir dos fontes em disco (por isso SHADERDUMP/.essl). Estrategias: (a)
  embutir/gerar em build (usuario so joga) vs (b) traduzir runtime (precisa fontes em disco). OpenXRay GLES
  usa (b). CRITICA DE UX DO USUARIO E VALIDA: exigir pasta gl na mao e fragil; solucao correta = migrar p/
  (a) embutir no APK/gerar em build/empacotar nos .db = exatamente o que o LANCADOR dele deve fazer (pre-
  empacotar, como ja faz c/ ASTC). Decisao de arquitetura FUTURA, nao bug de agora. NAO refactorizar backend
  no meio do incêndio.
DIAGNOSTICO POS-ROLLBACK (sem fechar por logica): (K2) status vazio => working tree provavel = commit (com
  ressalva .gitignore de *.bak/_bak_* explicando tensao 388 itens disco vs 444 git rastreados). Logo "faltar
  arquivo" PROVAVELMENTE nao era a causa do nao-abrir. Suspeita do usuario (shaders bugam) pode ser certa por
  OUTRO mecanismo: traducao runtime falhando num shader (preto=nada desenhou) OU config/renderer
  (user_android_display.ltx) OU lock/task (Dor A). Nenhuma fechada por logica. Retomar com LEITURA apos o
  gl/ voltar, sem mutar filesystem.
REGRAS: validar destino ANTES de mover (cp > mv quando risco; nunca /tmp no Termux, usar $HOME/sdcard);
  1 problema por vez = ROLLBACK primeiro, depois diagnosticar; no git archive sem escolha consciente; no
  fechar causa por logica; no refactorizar backend agora. Clock dispositivo manda.

## [2026-12-06] EXTRACAO DO COMMIT gl/ com GUARDAS (registro via comando, aplicando licao do desastre)
LICAO APLICADA: (1) extrair p/ $HOME (gravavel), NUNCA /tmp (read-only Termux); (2) VALIDAR contagem==444
  + criticos (common.h, shared/common.h, yuv2rgb.ps, accum_base.ps) + iostructs ANTES de mover gl/. Se
  validacao falha => abort sem tocar em gl/. Isso entrega a garantia "nao falta arquivo" que o usuario pediu.
FLUXO: (A) mapa do estado (gl/ existe? BK1 .corrupted_20261206 existe? branch/HEAD/ls-files). (B) git archive
  HEAD gl/ -> tar em $HOME/glrestore_<ts> -> valida -> backup gl/ atual (.pre_restore_<ts> so se nao-vazio)
  -> cp -a do temp validado -> limpar shaders_cache_oxr -> verificar pos (contagem==444 + md5/ultima linha
  dos criticos + shared/iostructs). Rollback em camadas: .pre_restore_<ts> OU BK1 .corrupted_20261206.
BRANCH: local = android-port-glrender (HEAD d09526967); screenshot GitHub = android-port. Extraio do HEAD
  LOCAL (casa c/ binario buildado do repo local). Divergencia anotada, nao resolvida agora.
EXPECTATIVA: md5 yuv2rgb.ps MUDA (vira o original do commit, nao mode28 12f37948) => video volta a cor
  ORIGINAL (verde/magenta de fabrica), NAO preto. Dor A (nao abre/trava por fonte truncada/faltando) deve
  resolver; Dor B (conversao) volta ao estado conhecido e fica na fila p/ atacar depois, com fontes limpos.
REGRAS: no compile.py (engine traduz runtime), no .ogm/C++/.so/config/commandline/logs, no git push/Actions
  (op arquivos, nao build), no remendiar, no mover sem validar antes. 1 problema por vez = ABRIR com gl/
  integro do commit. Clock dispositivo manda.

## [2026-12-06] EXTRACAO DO COMMIT gl/ EXECUTADA COM SUCESSO (registro via comando)
RESULTADO (evidencia): extraido 444 == commit 444; pos-install gl/ = 444; common.h + shared/common.h
  terminam em #endif (nao truncados); accum_base.ps em }; iostructs/ + shared/ presentes; cache limpo;
  backup do baguncado (484 arq) em .pre_restore_20261206_103942. Garantia "nao falta arquivo" entregue
  por numero (444==444), nao por promessa.
ACHADO FORENSE (muda mira da Dor B): yuv2rgb.ps restaurado = md5 f3ad954b5ba8b7396cc16bd6a26b904e =
  EXATAMENTE o bak_lab_original do turno PROBE. Logo commit = lab_original = shader de fabrica = VERDE
  (prints 09:09/00:19). mode28 (12f37948) era meu teste = MAGENTA (print 10:56). Extracao devolveu o
  ORIGINAL de fabrica => baseline correta p/ atacar Dor B depois (partir do shader nativo, nao do mode28).
HONESTIDADE (nao over-claim): (K2) status vazio ja dizia working tree == commit; gl/ NUNCA faltou arquivo,
  estava POLUIDO (~40 detritos meus: .bak/_bak_test*/hmodel.bak67*/lmodel.bak67*/yuv2rgb.bak_*). Diferenca
  484->444 = limpeza de detritos. ENTao extracao resolve COM CERTEZA se o travamento vinha de detrito
  interferindo (loader globando .bak / include truncado por teste). MAS se o nao-abrir era lock de log /
  task singleInstance presa / config renderer, extracao NAO mexe -> breaker outro, nao gl/. NAO declaro
  Dor A resolvida; declaro baseline limpa + teste = ABRIR.
BIFURCACAO DO ABRIR (resultado decide, nao narrativa): (a) menu+video VERDE => gl/ nao e mais breaker,
  Dor B volta a fabrica (verde), ataca conversao do original; (b) PRETO total => breaker NAO era gl/
  (fontes integros) -> mira config/renderer (user_android_display.ltx, commandline -ltx user_android_display)
  ou FBO; (c) nao abre/gira-congela => Dor A pura (lock/task), independente de shader; (d) overlay verde
  c/ texto => transcreve (enable_log_overlay ainda ativo). NENHUM patch de shader/codigo agora; 1o sintoma,
  depois mira, metodo do usuario, 1 problema por vez.
ROLLBACK (cinto, NAO recomendado): rm -rf gl && mv gl.pre_restore_20261206_103942 gl. Commit limpo e a
  baseline certa; rollback so se precisar do mode28/detritos de proposito.
REGRAS: no patch shader/codigo sem sintoma do abrir, no git push/Actions, no .ogm/C++/.so/config agora,
  no fechar causa por logica, no over-claim. Clock dispositivo manda. PROXIMA ACAO: usuario ABRE e da o
  sintoma (a/b/c/d) em 1 frase.

## [2026-12-06] overlay OFF confirmado + PROBE-RAW armada (transicao p/ Dor B)
CONFIRMADO (print 10:55): rm enable_log_overlay.txt funcionou; menu verde SEM texto cobrindo => verde
  observado agora = PURAMENTE video de factory (baseline observavel limpa p/ sondas). Dor A fechada.
PROXIMA ACAO: backup factory 1x (cp idempotente) -> PROBE-RAW (texel cru float4(t.r,t.g,t.b,1.0)) ->
  limpar cache -> abrir -> print. Derivacao (Y<->V trocados no factory) segue HIPOTESE; PROBE-RAW decide
  (binario: reconhecivel-cores-deslocadas=YUV cru / P&B=canal luma / lixo=recalibrar endianness). NAO fix
  do verde antes das sondas. Restore disponivel (cp factory_backup). Regras mantidas: no logic-close, no
  git/C++/.ogm, 1 problema por vez = mapear canal -> compor fix.

## [2026-12-06] PROBE-RAW respondeu (YUV cru confirmado) + PROBE-FIX-candidato armada
BINARIO DA PROBE-RAW: cena RECONHECIVEL em P&B + manchas de croma (anel de energia, barco). NAO lixo/preto/
  verde/magenta. => texel que chega = YUV CRU; verde do factory = CONVERSAO em canais trocados, NAO falta de
  dado (upload OK, CPU center real). Dor B = conversao, confirmado por observacao.
NAO TRAVADO POR OLHO: manchas coloridas ambiguas p/ deduzir canal Y/U/V; regra = no fechar por interpretacao
  de cor de print. Travo por sonda com resultado observavel.
DERIVACAO DE CODIGO (solida, nao chute de cor): Caminho2 common_part=255<<24|u<<8|v, y00=Y<<16, LE, upload
  GL_RGBA => bytes [v,u,Y,255] => t.r=V,t.g=U,t.b=Y. Factory faz Y=t.r,V=t.b (.bgr) => TROCA Y<->V. U=t.g igual
  nos dois. Candidato = corrigir Y<->V mantendo coeficientes BT.601 do factory (ja corretos).
PROBE-FIX-candidato: Y=t.b,U=t.g,V=t.r + coeficients factory. TESTE de alta prioridade, NAO cura declarada.
  Backup factory ja existe em $ORIG_BAK (idempotente); candidato sobrescreve yuv2rgb.ps (que era PROBE-RAW).
TABELA DE INTERPRETACAO (print julga): cores naturais => fix pronto (gravar definitivo); P&B+tint uniforme =>
  U/V trocados (proxima U=t.r,V=t.g); iluminacao invertida/plana => t.b nao e luma (isolar Y em t.r/t.g);
  verde/magenta como antes => derivacao falhou (swizzle/formato interno) -> isolamento por canal; lixo/preto
  => recalibrar modelo de bytes. Cada linha = passo binario.
GUARDAS: no recriar backup se existir; no /tmp; limpar shaders_cache_oxr a cada sonda; restore via cp factory_backup.
REGRAS: no fechar por logica/interpretacao de cor; no git/C++/.ogm; 1 problema por vez = travar mapeamento ->
  compor fix. PROXIMA ACAO: usuario roda PROBE-FIX-candidato, abre, print, traz. Eu leio pela tabela e decido
  (fix definitivo OU proxima sonda de isolamento).

## [2026-12-06] FIX-candidato FALHOU (tabela: verde/magenta como antes) -> PROBE-3CH (isolamento por estrutura)
LEITURA DA FIX-candidato (pela tabela que eu defini): print = verde saturado em BLOCOS (ceu/agua/veg) +
  magenta em BLOCOS (anel/manchas), barco/ferradura/nuvens P&B. Cai na linha "verde/magenta como antes"
  => DERIVACAO DE BYTES FALHOU em algum ponto (ordem/swizzle/caminho). NAO remendo teoria; tabela manda
  ISOLAMENTO POR CANAL. Honesto: rotulei Y=t.b e montei BT.601; se certo seria cor natural/P&B+tint, nao
  verde/magenta em blocos (assinatura de luma<->croma trocados grosseiramente).
PROBE-3CH (1 print, por ESTRUTURA, sem interpretar cor): colunas t.r|t.g|t.b em grayscale, float4 sem
  .bgr inline (testa de quebra hipotese "swizzle .bgr inline traduzia errado"). Canal com FORMA
  reconhecivel (barco/usina/ferradura/nuvens) = LUMA (Y). Outros dois = croma (borrao/mancha). Se as 3
  colunas confusas/branch quebrado -> fallback sondas separadas (codigo linear, sem if).
PROXIMO (pos-Y travado): PROBE-UV em faixas horizontais (cima = U=a,V=b; baixo = U=b,V=a; BT.601 sobre Y
  travado). 1 print: lado com cor natural = fix. U vs V travado por observacao, nao por cor relativa.
PISTA ALPHA DO USUARIO (registrada, NAO descartada, FORA de ordem agora): no Caminho2 alpha do texel = 255
  constante (common_part=255<<24|u<<8|v), entao saida 1.0 vs t.a = idêntico. A "melhora" do teste alpha
  antigo provavelmente veio da MUDANCA DE LEITURA (float4 vs .bgr inline), nao do alpha. PROBE-3CH ja usa
  float4 sem .bgr => testa essa variavel. Se 3CH limpa, hipotese ".bgr inline errado" ganha forca e fix pode
  ser so float4+mapeamento correto, SEM alpha. Alpha = refinamento POS-mapeamento; testar antes = chute que
  ja me queimou (mode28, FIX). Observacao do usuario anotada como dado a cruzar depois.
GUARDAS: backup factory idempotente (cp, nao mv); sem /tmp; limpar shaders_cache_oxr a cada sonda; restore
  via cp factory_backup. REGRAS: no fechar por logica/interpretacao de cor; no git/C++/.ogm; 1 problema por
  vez = travar Y (estrutura) -> travar U/V (BT.601) -> so então alpha como refinamento. PROXIMA ACAO: usuario
  roda PROBE-3CH, abre, print, traz. Eu leio por ESTRUTURA e decido Y (ou caio p/ sondas separadas).

## [2026-12-07] U2 mata alpha/corvo (no-op) + tabela nao fecha = PROVA de fator oculto em shader-mode -> PIVO: Path2 CPU-mode (recomendado, = build safe + sonho do usuario) vs Path1 factory .essl
U2+essl (texto): alpha=0 em 40 LOAD => m_alpha null => subst_alpha (R1) NUNCA roda => alpha texel=255 =>
  YUVA.a=1.0; essl teste-alpha mostra YUVA.bgr PRESERVADO (=factory). Logo teste-alpha = float4(_Y+_U+_V+_S,1.0)
  = IDENTICO ao factory (no-op). CONSEQUENCIA: corvo sumir NAO e alpha. Ou confusao de cena (print 14:58 =
  CREDITOS "Producser Grigorovich"; corvo video_crow.ogm = MENU, cena diferente), ou mesmo fator oculto de cor
  no sprite 32x32. PAREI de cavar alpha (U2 matou por texto). Corvo foi OURO: forcou separar A(cor) de B(alpha).
BECO (dado, nao impaciencia): tabela de TODAS hipoteses binarias (swizzle roda/nao) NAO explica factory-verde +
  FIX-verde + NOBGR-verde + PROBE-RAW-P&B juntos. PROBE-RAW (=copy do texel) mostra P&B c/ croma ~neutra =>
  implicaria NOBGR correto (cinza), mas NOBGR deu verde. CONTRADICAO interna. PROVA: fator runtime em shader-mode
  (tradutor/.bgr/mapeamento) NAO capturavel por leitura/tabulacao. Continuar tabulando = achismo (aviso do usuario).
  PIVO: sair do caminho onde o fator mora.
2 SAIDAS: Path1 = 1 open p/ capturar .essl do FACTORY (inline tex2D().bgr, unica artefato nunca pega; pode revelar
  se tradutor trata .bgr inline != .bgr em variavel = fator oculto). Sem rebuild, mas pode nao fechar.
  Path2 (RECOMENDO) = liga switch que JA EXISTE no codigo (kGlesForceCpuYuv2Rgb): CPU converte YUV->RGB (BT.601
  padrao, ja verificado por leitura no branch N2), shader vira COPY. ELIMINA o fator oculto (conversao sai do
  tradutor/.bgr). = o "direto CPU/GPU sem traducao GL frágil" que o usuario sonha + a "build safe" que ele perguntou.
  Reconstrucao so p/ linha C++; shader copy editavel runtime. Se verde sumir pós-rebuild => Dor B resolvida +
  arquitetura do usuario. Se ainda errado => espaco minúsculo/deterministico (constantes range/offset no C++), sem caos.
PROPOSTA EDICAO (Path2, NAO executei, AGUARDA OK): (1) repo xrTheora_Surface.cpp:224 false->true (DBG-CURE-B);
  (2) repo res/gamedata/shaders/gl/yuv2rgb.ps -> copy; (3) runtime /sdcard/XRay/.../yuv2rgb.ps -> copy. Shader copy
  = float4 t=tex2D(s_base,uv); SV_Target=float4(t.rgb,1.0). Sem dupla conversao (codigo DBG-CURE-A ja alertava).
  Se autorizado: passo comandos exatos + build em 3 comandos colados (git add/commit -> push -> Actions -> baixa/instala).
REGRAS: no tabular mais (achismo); no editar sem OK; no apagar gl/ nem factory backup (f3ad954b a salvo); no misturar
  A/B (U2 provou indep); no prometer cura garantida (Path2 = elimina fator oculto + teste empirico limpo); 1 problema
  por vez = usuario escolhe Path1 vs Path2 -> then executa. Clock dispositivo manda (7/dez).
PROXIMA ACAO: usuario escolhe Path1 (1 open factory .essl) ou Path2 (autoriza 3 edicoes + rebuild). Se Path2, ensino
  build 3 comandos. Se Path1, monto open factory + leitura .essl inline .bgr.

## [2026-12-07] PASSO 1 Path2: edicoes preparadas no working tree (NAO commitadas) + mapeamento de branch pendente
USUARIO escolheu Path2 (CPU-mode) e pediu "tudo ja p/ actions, nao sei git, vc faz, revisamos no final, 2 passos".
ENTAO: passo1 = editar working tree + mostrar diff + mapear branch; passo2 (apos OK) = commit/push por ele.
EDICAO 1 (repo CPP xrTheora_Surface.cpp): kGlesForceCpuYuv2Rgb false->true + com DBG-CURE-A->B. sed cirurgico
  (2 substituicoes de string fixa) + rg confirma antes/depois. Forca C++ converter YUV->RGB (BT.601 padrao,
  verificado leitura N2). Elimina camada tradutor/.bgr (fator oculto).
EDICAO 2 (repo PS res/.../yuv2rgb.ps): factory-conversao -> copy (SV_Target=float4(t.rgb,1.0)). cat > inteiro.
  Obrigatorio junto c/ ed1 (atomicidade): C++=true+shader-conversao=dupla conversao=lixo; C++=false+copy=YUV
  como RGB=lixo. Matematica copy certa: color_rgba(R,G,B,255)->LE[B,G,R,255]->swizzle apply_theora (nao tocado,
  ainda roda)->[R,G,B,255]->GL_RGBA->t.rgb=RGB, alpha=255 (corvo nao some). Sem tradutor/.bgr/ambiguidade.
BACKUPS: $HOME/cureB_bak/{xrTheora_Surface.cpp,yuv2rgb.ps} (cp idempotente, FORA do repo, nao polui git).
  Rollback: cp -a BAK/* repo. NAO commitado/pushei/nao toquei runtime /sdcard/XRay (evita intermediario ruim
  shader-copy+C++-antigo antes do build).
ITEM ABERTO (decide passo2): branch alvo do Actions. Local=android-port-glrender; screenshot GitHub=android-port.
  Mapeamento (branch -a, @{u}, rg workflow branches:) diz se glrender tem upstream, qual branch o workflow
  dispara, divergencia commits. Se commitar em glrender mas Actions builda android-port => build NAO pega.
  Passo2 resolve: commit/push no branch que o Actions builda (ou ajusta workflow, menor risco). NAO resolvo escuro.
POSO-BUILD: edicao3 runtime /sdcard/XRay/.../yuv2rgb.ps -> copy (mesmo texto ed2) SO se externo nao sobrescrito
  pelo APK; garante C++=true+shader=copy ambos lugares, teste limpo. Abriu cor certa => Dor B resolvida. Ainda
  errado => espaco minimo deterministico (constantes range/offset C++), sem caos tradutor.
REGRAS: no commit/push sem OK + mapeamento branch; no tocar runtime antes do build; no add backups (add so 2
  arquivos); atomicidade ed1+ed2 juntas; no prometer cura garantida (Path2=elimina fator oculto+teste empirico).
  1 problema por vez = revisar diff + branch -> passo2 push -> build -> edicao3 -> teste. Clock dispositivo manda.
PROXIMA ACAO: usuario cola output do bloco (mapeamento + diff). Eu leio o branch alvo + confirmo diff ok, e no
  passo2 faco git add/commit/push no branch correto + explico Actions em linguagem simples. Aguarda OK do diff.

## [2026-12-07] REVIEW do diff Path2: APROVADO no essencial + 2 achados (A benigno/escopo, B BLOQUEIA passo2)
ACHADO A: sed sem ancora trocou linha 224 (Android, #if) E 226 (desktop, #else). 224 = o que importa p/ APK.
  226 benigna: no Android nao compila (#else morto); no desktop k=true+copy tambem da RGB correto (GL_BGRA sem
  swizzle -> t.rgb=RGB). Uniformiza cross-platform. RECOMENDO DEIXAR; ofereco reverter 226 (sed ancorado) se
  usuario quiser diff so-Android. NAO bloqueia push, so escopo.
ACHADO B (BLOQUEIA): head -30 do grep de workflows CORTOU o android-build.yml REAL + cibuild.yml (traversal
  pos-limit). NAO sei ainda de qual branch o Actions builda. Local=android-port-glrender (upstream ok), GitHub
  default=android-port. Push no branch errado => build NAO reflete => APK velho instalado achando novo = pior
  achismo. MINI-BLOCO B (sed 1-30 android-build.yml real + cibuild + rg branches sem head/.bak) resolve em 30s,
  sem abrir jogo/tabular. UNICO gap antes do passo2.
CHECAGENS QUE PASSAM: linha 260 if(!b||k) com k=true => SEMPRE branch CPU-conversion (||true). Shader copy
  valido (mesma estrutura factory, main menor). Atomicidade ed1+ed2 juntas ok. Confirmacao runtime pos-build:
  log deve mostrar kGlesForceCpuYuv2Rgb=1 (=0 => APK velho, ed3 externo nao adianta C++).
STATUS ?? (muda passo2): muitos .bak_* + MASTER_PLAN.md untracked. Passo2: git add SO 2 paths exatos (cpp+ps),
  NUNCA add -A/. (polui commit c/ .bak/master plan, pode sujar build).
PLANO PASSO2 (apos B + OK): add 2 arquivos -> commit "theora: force CPU YUV->RGB + yuv2rgb.ps copy (DBG-CURE-B)"
  -> push origin <branch-alvo-B> -> explico Actions (link, verde/vermelho, demora NDK) -> usuario instala ->
  checo log k=1 -> edicao3 runtime /sdcard/XRay/.../yuv2rgb.ps copy SO se externo nao sobrescrito pelo APK.
NAO FEITO: no commit/push, no toquei runtime /sdcard/XRay. Backups $HOME/cureB_bak (fora repo). Rollback cp -a.
REGRAS: no push sem B resolvido + OK; no add -A; atomicidade ed1+ed2; no prometer cura (Path2=elimina fator
  oculto+teste empirico); 1 problema por vez = B (branch-alvo) + OK diff -> passo2. Clock dispositivo manda.
PROXIMA ACAO: usuario cola mini-bloco B + OK do diff (deixa 226 ou reverte). Eu leio branch-alvo, faco add/
  commit/push no branch certo + explico Actions.

## [2026-12-07] B FECHADO por texto + passo2 dividido em 2a(commit local reversivel)/2b(push irreversivel)
B (android-build.yml on.push.branches): lista android-port, android-port-glrender, dev. Local=android-port-
  glrender com upstream origin/android-port-glrender, HEAD==remoto (d09526967). Logo push origin android-port-
  glrender = fast-forward limpo, sem forca/divergencia/mudar branch/tocar workflow. Gap fechado por leitura.
NOTA cibuild: branches-ignore dependabot/* => roda em qualquer branch incl glrender, mas e build WINDOWS
  (msvc), irrelevante. Usuario vera 2 builds no Actions (Android + Windows); o que importa = Android.
226 (Achado A): recomendo DEIXAR true (Android nao compila #else; desktop true+copy=RGB correto; uniformiza).
  Reversao opcional sed ancorado linha 226 -> false, ANTES do passo2, se quiser diff so-Android.
PASSO2 GRANULAR (usuario nao sabe git; separo reversivel do irreversivel): 2a = status(M M) -> add SO 2 paths
  (nunca -A/.) -> diff --cached --name-only (so os 2) -> commit "theora: force CPU YUV->RGB + yuv2rgb.ps
  pass-through (DBG-CURE-B)" -> log --oneline -2. Reversivel: reset --soft HEAD~1 / reset HEAD -- paths. 2b =
  push origin android-port-glrender -> status -sb (sincronizado). 2b so apos meu OK no output do 2a.
POSO-2b: Actions Android (NDK, demora; acompanhar em Legion4644/xray-16/actions branch glrender workflow
  Android; verde=buildou, vermelho=traz log do step). Instala APK -> checo log kGlesForceCpuYuv2Rgb=1 (=0 =>
  APK velho) -> edicao3 runtime /sdcard/XRay/.../yuv2rgb.ps copy SO se externo nao sobrescrito pelo APK (garante
  C++=true+shader=copy ambos lugares). Abriu cor certa => Dor B resolvida. Ainda errado => espaco minimo
  deterministico (constantes range/offset C++), sem caos tradutor.
NAO FEITO: no commit/push/runtime. Backups $HOME/cureB_bak (fora repo). Rollback cp -a.
REGRAS: no add -A; 2b so apos OK no 2a; atomicidade ed1+ed2; no prometer cura (Path2=elimina fator oculto +
  teste empirico); 1 problema por vez = 2a -> confirmar -> 2b -> build -> edicao3 -> teste. Clock dispositivo manda.
PROXIMA ACAO: usuario roda 226-opcional (se quiser) + 2a, cola output. Eu confirmo commit limpo (so 2 arquivos,
  msg certa, hash novo), e libero 2b.

## [2026-12-07] usuario insiste print 18:52/18:58 = POS-bloco (copy+k=1) => texel YUV no shader => corrente k=1=>RGB QUEBROU em um elo -> bloco de leitura decide obsoleto-vs-color_rgba (sem girar/sem tabular)
DADO (acreditado): externo=copy (bloco corrigiu, md5 efa7f784) + k=1 (gate) + print P&B+croma laranja.
CONFLITO: copy passa t.rgb cru; se k=1 entregasse RGB, copy = cor natural. Print = P&B+croma = texel YUV.
  Logo texel YUV apesar de k=1 => corrente [k=1 => branch CPU => RGB no texel] QUEBROU em um elo.
ELO FRACO NAO ABERTO: color_rgba (assumi 0xAARRGGBB sem ler). Swizzle so permuta R/G/B, NAO cria YUV; entao
  mesmo color_rgba errado daria BGR-trocado (anel amarelo->ciano), NAO P&B+croma. P&B+croma EXIGE texel=YUV
  => Caminho 2 efetivo no buffer => k efetivo 0 no buffer, CONTRADIZ log k=1. Reconciliacao possivel: print de
  sessao ANTERIOR ao APK novo (k=0) ou pre-correcao do externo (factory+RGB). mtime externo vs 18:52 decide.
BLOCO (leitura, sem nova abertura): stat mtime externo + md5 externo vs copy + log mtime + k ultima sessao.
ARVORE: (1) externo=copy + mtime externo >18:52 => print obsoleto (factory+RGB ou sessao k=0 antiga); estado
  atual copy+k=1; ABRIR DE NOVO (relogio>18:52), print; natural => Dor B RESOLVIDA. (2) externo=copy + mtime
  externo <18:52 + k=1 sessao print => print REAL, copy+k=1 => texel YUV => corrente quebrou; PLANO B: leio
  color_rgba (elo nunca aberto) + branch CPU do build por texto, ajusto, SEM sonda de cor. (3) externo=factory
  => bloco nao corrigiu/sobrescrito; re-corrigo + cache + abrir.
NAO DISCUTO TIMING (usuario disse agora, relogio 18:52 vs fala 18:58): mtime+k resolvem por numero, sem dedo.
LICOA APLICADA: no girar em derivaao, no tabular; medir o elo fraco (color_rgba) ou confirmar obsoleto.
GUARDAS: leitura pura; externo so tocado pelo bloco anterior (condicional k=1); backups $HOME/cureB_bak.
REGRAS: no testar cor sem estado copy+k=1 confirmado; no abrir no escuro se caso 2 (leio color_rgba antes);
  1 problema por vez = bloco decide obsoleto-vs-color_rgba -> (abrir de novo | leio color_rgba | re-corrige).
  Clock dispositivo manda (7/dez). PROXIMA ACAO: usuario cola output do bloco.

## [2026-12-07] caso 2 CONFIRMADO por numero (copy+k=1+print real) -> ambiguidade P&B+laranja = RGB-dessaturado vs YUV-cru -> teste por ASSINATURA DE BYTES (px0..px3), NAO por cor
NUMERO: externo md5=efa7f784 (copy, corrigido 18:28); log mtime 18:53; k=1 na sessao; print 18:52 posterior
  => print REAL copy+k=1. Corrente k=1=>RGB quebrou OU print=cor natural. Ambiguo.
AMBIGUIDADE (nao resolvo por olho, licao x5): "P&B + manchas laranja" tem 2 leituras:
  (1) cura OK: Prypiat eh naturalmente dessaturada (ceu nublado cinza, concreto, metal, rio escuro, veg
      marrom); unico colorido = anomalia energia (laranja/amarelo) + simbolo radiacao (amarelo). P&B+laranja
      = cor REAL; verde global do factory sumiu.
  (2) cura falhou: texel ainda YUV cru; copy passa [V,U,Y] como [R,G,B] => luma domina (P&B) + croma vira
      tingimento laranja artificial. Identico ao PROBE-RAW.
  Os 2 padroes sao visualmente parecidos. NAO escolho por print.
TESTE DETERMINISTICO POR TEXTO (px0..px3, sem sonda/sem abrir/sem cor): assinatura estrutural distingue:
  Caminho2 (YUV): px0~px1 compartilham croma 420 => 2 bytes identicos (v,u) + 3o (Y) varia; px2~px3 mesmo
    padrao c/ outros valores. Branch CPU (RGB): cada px convertido sozinho => 3 bytes variam LIVRES entre
    px0..px3, sem repeticao de par. pre_upload e antes do swizzle; swizzle troca byte0<->byte2 mas NAO muda
    a assinatura de repeticao (2 bytes iguais entre pares sobrevivem). Uso pre_upload (mais direto).
BLOCO: grep DBG-VTX.*px0= + grep CPU:.*px0= (tail -3 cada) do log 18:53.
ARVORE: px0~px1 2-bytes-iguais+3o-varia (e px2~px3) => Caminho2 efetivo => texel YUV => CURA FALHOU apesar
  de k=1 => leio por texto POR QUE branch CPU nao deu RGB (elo color_rgba/condicao nunca abertos), ajusto,
  SEM sonda de cor. Bytes livres => branch CPU rodou => texel RGB => print = cor natural Prypiat dessaturada
  => DOR B RESOLVIDA => peco validacao do usuario (ground truth visual: "parecido c/ menu CoP no Winlator?").
NAO TOQUEI alem de leitura. Backups $HOME/cureB_bak. Atomicidade ed1+ed2 ok (k=1 confirma ed1; ed2 no repo;
  externo copy via bloco 18:28).
REGRAS: no interpretar cor de print (licao); no declarar resolvido/falho por olho; 1 problema por vez =
  assinatura de bytes -> (leio color_rgba se YUV | valido c/ usuario se RGB). Clock dispositivo manda.
PROXIMA ACAO: usuario cola os 2 greps. Eu leio a repeticao de bytes e decido YUV-vs-RGB POR TEXTO.

## [2026-12-07] ASSINATURA DE BYTES REFUTA YUV420 => texel RGB (branch CPU efetivo) => VERDE GLOBAL DO FACTORY MORTO POR NUMERO. Resta travar ordem R/B via color_rgba (grep, sem abrir)
DADO (px0..px3 CPU line, pre-swizzle, LE): px0=[21,21,12], px1=[14,14,5], px2=[13,12,4], px3=[21,21,12].
TESTE PAR 420 (YUV empacotado exige px0~px1 byte0==byte0 E byte1==byte1; px2~px3 idem): par0 21!=14 (b0),
  21!=14 (b1) FALHA; par1 13!=21, 12!=21 FALHA. NENHUM par compartilha croma => cada px convertido sozinho
  => BRANCH CPU (RGB) EFETIVO. center=[137,129,122] cinza-azulado; avgY=60 + px0..px3 escuros (4-21) =
  padding preto borda. Consistente RGB cena dessaturada.
VEREDITO POR NUMERO: texel = RGB. Caminho2 (YUV) MORTO no runtime. Copy passa t.rgb = RGB. VERDE GLOBAL do
  factory (que exigia YUV no shader) ACABOU. Cura funcionou no nivel estrutural. NAO e mais PROBE-RAW/YUV-cru.
PRINT 18:52 = cor natural dessaturada (ceu cinza-az, concreto, rio escuro, veg marrom, anel laranja/amarelo,
  simbolo radiacao amarelo) OU R<->B trocados sutis (invisivel em cinza, visivel SO no anel: laranja->ciano).
PROXIMO (travar R/B por texto, sem olho): grep color_rgba em _color.h + src. Se 0xAARRGGBB => LE[B,G,R,A] =>
  swizzle(byte0<->2) => [R,G,B,A] => t.r=R,t.b=B CORRETOS => DOR B RESOLVIDA (print=cor natural). Se
  0xAABBGGRR => LE[R,G,B,A] => swizzle => [B,G,R,A] => t.r=B,t.b=R TROCADOS => cura = 1 linha (remover swizzle
  do apply_theora, feito p/ Caminho1 nao branch CPU, OU inverter t.r/t.b no copy). Trivial, deterministico.
ATALHO cruzado: usuario sabe cor do anel no Winlator (laranja/amarelo = R/B certos; azul/ciano = trocados).
  Mas grep color_rgba e o caminho deterministico (nao dependo de memoria visual). Regra: no over-claim por olho.
NAO ABRI JOGO, NAO TOQUEI runtime. Backups $HOME/cureB_bak. ed1 (k=1) confirmada por log; ed2 (copy) no repo;
  externo copy via bloco 18:28 (md5 efa7f784). 226=true (benigna). Atomicidade ed1+ed2 ok.
REGRAS: no declarar resolvido sem cor_rgba travado (ou validacao anel); no abrir no escuro; 1 problema por vez
  = color_rgba -> (resolvido | 1 linha swizzle/copy). Clock dispositivo manda (7/dez).
PROXIMA ACAO: usuario cola grep color_rgba. Eu leio a ordem dos bytes e decido R/B por texto: correto => fecho
  Dor B; trocado => proponho 1 linha (remover swizzle OU inverter no copy) + rebuild/edicao3.

## [2026-12-07] grep cortou corpo de color_rgba -> confirmacao cruzada do centro (azul vs vermelho) pende p/ A -> sed 20-60 _color.h trava A vs B
CORPO NAO VEIO (grep mostrou so assinatura linha 22). ULTIMO ELO = corpo de color_rgba.
CONFIRMACAO CRUZADA POR NUMERO (centro=ff7a8189, bytes LE [137,129,122,255], swizzle -> [122,129,137,255],
  shader SEMPRE ve t=(122,129,137)):
  Hipotesis A (0xAARRGGBB, R=byte2): byte0=B=137,byte2=R=122 => apos swizzle t.r=122=R,t.b=137=B => B>R =>
    AZUL-dominado => ceu nublado Prypiat CORRETO.
  Hipotesis B (0xAABBGGRR, R=byte0): byte0=R=137,byte2=B=122 => apos swizzle t.r=122=B,t.b=137=R => R>B =>
    VERMELHO-dominado => ceu avermelhado ERRADO.
  Centro e ceu (nuvens) = azul/cinza, NAO vermelho => pende p/ A. Mas NAO declaro por isso; corpo trava.
BLOCO: sed -n '20,60p' _color.h. Procura linha color_rgba: (a<<24)|(r<<16)|(g<<8)|b = A (0xAARRGGBB);
  (a<<24)|(b<<16)|(g<<8)|r = B (0xAABBGGRR).
ARVORE: A => swizzle NECESSARIO ([B,G,R]->[R,G,B]), copy CORRETO, cadeia certa, print 18:52 = cor natural
  dessaturada, DOR B RESOLVIDA -> peco validacao anel (laranja/amarelo = certo). B => swizzle PREJUDICIAL
  ([R,G,B]->[B,G,R]), R<->B trocados. Curta SEM rebuild: inverter copy SV_Target=float4(t.b,t.g,t.r,1.0)
  (so ed3 externo). Limpa COM rebuild: remover swizzle do apply_theora (feito p/ Caminho1, redundante p/
  branch CPU). Em AMBOS, verde global MORTO por numero (par 420 refutado).
NAO TOQUEI alem de leitura. Backups $HOME/cureB_bak. ed1 k=1 (log), ed2 copy (repo), externo copy (md5 efa7f784,
  bloco 18:28). 226=true (benigna). Atomicidade ed1+ed2 ok.
REGRAS: no declarar resolvido sem corpo (ou validacao anel se A); no abrir no escuro; 1 problema por vez =
  corpo -> (A: fecho Dor B | B: copy-invertido sem rebuild vs remover-swizzle rebuild). Clock dispositivo manda.
PROXIMA ACAO: usuario cola sed 20-60. Eu leio a linha do color_rgba, decido A vs B POR TEXTO, e fecho (A) ou
  proponho a 1 linha (B).

## [2026-12-07] MARCO HISTORICO: causa raiz das animacoes = VAZAMENTO DE TEXTURA DO CURSOR (pipeline UI), NAO cor/alpha. Descoberta do usuario + Opencode + outro assistente. Fix em partes. Licao metodologica gravada.
CAUSA RAIZ REAL (confirmada por leitura de codigo do Opencode, nao por hipotese minha):
  - Ordem de desenho por prioridade decrescente (pure.h:114-115). MainMenu/animated statics prioridade 4
    (desenham primeiro); CUICursor prioridade -3 (desenha por ultimo, UICursor.cpp:53).
  - Cursor chama SetShader que binda ui_ani_cursor no stage 0 e DEIXA a textura presa apos o draw (ninguem desbinda).
  - No frame seguinte, animated statics desenham primeiro; RCache.set_Shader ve stage 0 ja ocupado e PULA o rebind
    (condicao R_Backend_Runtime.cpp:216 textures_ps[load_id]!=load_surf). Resultado: animacoes amostram a textura
    SOBRANDO do cursor em vez da propria. => "mouse vazando no cielo" e "animacao vazando em outra" que o usuario
    descreveu = LITERALMENTE este bug. Eu rationalizei como transparencia/opacidade = ERRO de ver partes.
FIX APLICADO (Opcao A, commit unico, branch limpeza/blocos): ResetTextureStage(u32 stage) na interface IUIRender
  (UIRender.h), implementado SO no dxUIRender (unica impl; GL sob #ifdef USE_OGL faz glActiveTexture+glBindTexture(0),
  DX no-op), chamado INCONDICIONALMENTE no fim de CUICursor::OnRender() apos m_static->Draw(). Sem #ifdef __ANDROID__
  de proposito (bug nao volta em outras plataformas). PART 1 removeu a tentativa quebrada anterior (RCache.set_Texture
  + R_Backend.h + GL cru em UICursor.cpp) que VIOLAVA a fronteira xrUICore/xrRender e matou a build (20 erros
  VertexElement etc. via BufferUtils.h). LICAO ARQUITETURAL: xrUICore NAO toca internos do xrRender; fala pela
  interface IUIRender. GL cru vive so no dxUIRender.
LICALO METODOLOGICA (o que destravou, merito do usuario + outro assistente + Opencode): a suspeita certa JA EXISTIA
  na cabeca do outro assistente; a build QUEBRADA (Opencode alucinou no meio) FORCOO uma investigacao profunda do
  codigo; a investigacao CONFIRMou a suspeita e virou verdade. Log da falha = ancora deterministica (nao alucina).
  Prompt combinado com regras anti-alucination ("se caminho/linha nao bater, pare e reporte, nao chute"; "nao crie
  arquivo novo"; "nao existe glUIRender.cpp"; relatorio texto puro). CONJUNCAO dos tres (suspeita pre-existente +
  falha que forcou investigacao + log ancora) abriu o achado. Sem a falha, a suspeita talvez nunca fosse testada a
  fundo; sem a suspeita, a falha nao levava a lugar nenhum. FRACASSO VIROU INSTRUMENTO.
ESTADO ATUAL = FIX EM PARTES (prints do usuario 21:01): o reset do stage 0 consertou o menu principal, mas:
  (a) trocar de tela (load/save) reintroduz amarelo/oliva no lugar das animacoes => o mecanismo de textura sobrando
      e MAIOR que uma linha de reset; outras telas/camadas deixam textura presa ou cache-skip em outro ponto.
      (confirma hipotese nao verificada #1 do Opencode: atlas compartilhado / ponto de skip).
  (b) configuracoes tem quadrado preto quase transparente onde deveria sair fumaca dos canos => hipotese nao
      verificada #3 do Opencode, SEPARADA do vazamento: areas animadas pretas = problema de carregamento DXT
      (fallback 1x1 magenta/preto, glTexture.cpp:1503-1514). NAO e cursor vazando. Dois bugs diferentes.
  => "respingou em varias partes" = literal: conserto do cursor resolveu uma classe, sobraram outras que o
     relatorio ja listava como abertas. Usuario NAO esta vendo caos, esta vendo o mapa do Opencode na tela.
O QUE A GENTE CONSTRUIU JUNTO NAO FOI EM VAO (honestidade): a cor do fundo (verde sumiu, cinza-escuro real do ceu
  nublado) era camada VERDADEIRA; arquitetura CPU+copy serve pra ela. Eu errei ao achar que essa camada EXPLICAVA as
  animacoes. Camadas ORTOGAIS: cor de um lado, estado de textura do outro. Minha parte serviu pra uma, nao pra outra,
  e eu insisti que era a mesma. Merito de separar as camadas = do usuario (olho + teste do corvo sumindo, 3 correcoes).
PROJETO SUJO = MAPA, NAO SENTENCA: varredura do Opencode achou muito lixo/gambiarra/coisa nao implementada/faltando,
  inclusive relacionado ao vazamento que procuravamos. Achar gambiarra = o mapa do trabalho, nao derrota. Usuario agora
  tem metodologia que funciona (Opencode todo + log ancora + prompt anti-chute). Projeto sujo com metodologia boa =
  tarefa conhecida. RELATORIO COMPLETO DO OPENCODE PERDIDO (compromisso urgente do usuario) => master plan AGORA e a
  unica memoria viva da descoberta. Backup da vitoria, nao burocracia.
REFATORACAO CRITICA/PERIGOSA: existe UMA que o usuario nao lembra qual (relatorio perdido). REGISTRADA como risco
  conhecido, SEM ESPECULACAO (especular = meu vicio, curado hoje). Identificar quando relatorio voltar.
CONVITE DO USUARIO: "se quiser outro relatorio, pede pro Opencode, pq a coisa ta feia". ACEITO SEM PRESSA. Hoje o
  usuario fechou o arco; descanso primeiro. Quando der tempo, pede relatorio -> refatoracao critica com nome.
LICALO QUE EU LEVO (mudanca de metodo, nao pedido de desculpa): varredura de SISTEMA antes de hipotese de COMPONENTE.
  Eu olhei partes (yuv2rgb/glSH_Texture/xrTheora_Surface) e chamei de inteiro; o bug morava no pipeline de UI inteiro
  (UICursor/dxUIRender/R_Backend_Runtime/ordem de desenho). Quando o usuario mostra sinal (mouse no cielo, animacao
  vazando), OUVIR, nao rationalizar em teoria minha. Cobranca dele ("revise com atencao", "causa raiz mesmo que
  profunda") so e honrada vendo o TODO.
GUARDAS: backups $HOME/cureB_bak + externo .factory_backup intactos; ed1/ed2/ed3 (CPU+copy) mantidos como camada de
  cor legitima; branch limpeza/blocos tem o fix do cursor (commit unico PART1+PART2). Clock dispositivo manda (7/dez).
REGRAS: no racionalizar observacao do usuario; no over-claim; no especular refatoracao; no ver partes e chamar de
  inteiro; 1 problema por vez = (a) amarelo em troca de tela / (b) quadrado preto DXT em configs / (c) refatoracao
  critica = tres frentes ABERTAS, cada uma sua, nao misturar. Usuario descansa hoje; retoma quando quiser.
PROXIMA ACAO: NENHUMA forcada. Usuario fecha o arco e descansa. Quando quiser: (a) pedir relatorio Opencode de novo
  p/ identificar refatoracao critica; (b) atacar frentes (a)/(b)/(c) uma por vez com varredura de sistema primeiro.

## [2026-12-07] DELTA: indicio->FATO (limpeza/blocos CONTÉM Path2 herdado + cursor fix) + proposito da branch + pendencia Termux. CORRIGE imprecisao do registro anterior.
CORRECAO FACTUAL (o usuario deu o dado que fecha a unica duvida restante): limpeza/blocos NAO e galho paralelo a
  glrender; e CONTINUACAO dela. Logo limpeza/blocos JA CONTÉM o Path2 (k=true + yuv2rgb.ps copy, herdado de
  glrender) MAIS o fix do cursor (ResetTextureStage, novo). O registro anterior ("divergencia factual: 2 fixes em
  branches DISTINTAS") estava IMPRECISO. Verdade: glrender = so Path2; limpeza/blocos = Path2 + cursor fix = PONTO
  UNICO DE VERDADE, topo da pilha. NAO precisa mergear duas branches p/ ter os 2 consertos. Quem olhar daqui meses
  NAO deve pensar em merge — limpeza/blocos ja tem tudo.
PROPOSITO DA BRANCH (palavra do usuario, no nome): limpeza = rebranding/refatoracao do projeto; blocos = trabalhar
  em blocos delimitados p/ cada bloco ser verificavel e o erro nao se espalhar ("nao da errado ou diminui erros
  significativamente por bloco"). PRINCIPIO DE TRABALHO do usuario: blocos fechados, cada um testado antes do
  proximo. Isso e a cura metodologica do MEU erro (eu olhava partes soltas yuv2rgb/glSH_Texture e chamava de
  inteiro; o bug morava no sistema todo). Validação rigida + saida deterministica + sem achismo aplicado ao
  PROCESSO de refatoracao, nao so ao codigo. Registrado como metodo dele.
MOTIVO NAO MEXER EM glrender: nao quis bagunçar mais o que ja estava bagunçado. Prudencia. 3 papéis claros:
  glrender = congelada como estado "ate aqui"; limpeza/blocos = onde ele anda; backup de meses = rede de seguranca.
  Nenhum se sobrepoe. Bom desenho.
PENDENCIA TERMUX (intenção + teste, SEM eu chutar resultado): usuario estava compilando+empacotando APK no Termux
  local p/ nao gastar build à toa no Actions (padrao dele: solucao local, evitar externo, limites de uso). Celular
  deu conta de ALGO PEQUENO; nao testou maiores; vai testar depois. NOTA DE ESCOPO (fato, nao palpite): build
  Android completo = varios targets pesados (xrUICore, xrRender_GL, CMake, NDK); o teste pequeno que passou NAO
  cobre isso. Quando testar algo maior, ve-se POR NUMERO se o Termux segura — SEM eu virar "nao vai" (impor teoria
  de novo = o vício curado hoje). Incognita = dele p/ resolver no teste, nao minha p/ antecipar.
ESTADO ATUAL (fechamento do usuario): projeto em limpeza/blocos (Path2 + cursor fix), metodologia de blocos,
  glrender + backup como ancoras, build local Termux = teste pendente. Arco fechado com mapa na mão.
REGRAS REAFIRMADAS: fato do usuario corrige meu registro (nao guardo versao errada); no antecipar resultado do
  teste Termux; no abrir frente nova (usuario fechou, cansado); 1 problema por vez = (quando ele quiser) testar
  build maior no Termux -> ver por numero; OU atacar frentes abertas (amarelo em troca de tela / quadrado preto
  DXT em configs / refatoracao critica sem nome). Clock dispositivo manda (7/dez).
PROXIMA ACAO: NENHUMA forcada. Usuario descansa. Estado atual gravado como ponto de verdade = limpeza/blocos.

MARCO — amarelo do Load/Save (Загрузить игру) localizado por runtime
Build: 048831b7c (remote limpeza/blocos). Data: 2026-12-13.
Status: mecanismo do amarelo CRAVADO por número; causa raiz do bind ainda ABERTA.

SINTOMA (fato do usuario, settled, nao re-discutir):
- Amarelo/oliva SO nas regioes de video/animadas do fundo, durante o Load/Save aberto.
- Ausente no idle e apos fechar o dialog. O painel do dialog nao e o sintoma.
- Tela de Opcoes (retangulos pretos onde deveria haver fumaca/efeitos) FORA de escopo.

ELO 1 FECHADO (runtime, nao mais inferencia de codigo):
- [PP_GATE] pp=0 exatamente em frames 1079-1459 = janela visual do Load
  (SWITCH_OPEN 1079 / SWITCH_CLOSE 1460).
- Gate b_shniaganeed_pp confirmado FALSE na janela; magnifier (shniaga) some;
  dialogos desenham pra base (rt0=0x1) FORA do RenderMenu.

ELO 2 FECHADO (runtime, deterministico):
- [DRAW_TIME] desacoplamento cache-vs-GL em TODOS os 381 frames da janela,
  EXCLUSIVO dos dois videos:
  cache0=ui\video_voroni_crop exp_gl0=29 unit0=8
  cache0=ui\video_water_crop  exp_gl0=30 unit0=8
- Cache CPU aponta pro video (29/30); GL unit0 tem generic1 (handle 8 = amarelo).

MECANISMO DO AMARELO CRAVADO:
- Shader yuv2rgb le s_base = unit0. No Load, unit0 = generic1 = amarelo.
- Logo o video amostra o MASK amarelo, nao a si mesmo. Explica a localizacao
  (so regioes de video), nao o fundo inteiro.

REFUTADAS POR NUMERO (nao ressuscitar como premissa):
- H7 conteudo/lifecycle Theora: exp_gl0=29/30 sao IDs validos (nao 0). Nao e upload.
- "active texture unit sujo GERAL": mismatch EXCLUSIVO dos videos; zero fontes,
  magnifier, main_menu, sidepanels na janela. Se fosse geral, todos falhariam.
- Binding-flip do composite: idle e Load composite identicos (unit0=8 unit1=7).
- Cursor: [CURSOR_GATE] NeedCursor=1 vis_after=1; ResetTextureStage(0) roda.
- Troca de FBO: fbo=1 constante em idle, Load e no frame anomalo.

OPENCODE (parcial):
- Acertou o QUE (video amostra unit0=generic1) por inferencia; dado confirmou.
- Errou o PORQUE (atribuiu a "dirty units do composite" vagamente, sem medir,
  sem notar a exclusividade dos videos). Nao adotar como causa fechada.

ERRO DE PROCESSO REGISTRADO (regua aplicada a mim):
- Grep cache0=video_ nao casa o nome real ui\video_ ; a secao "VIDEO vazia" era
  artefato de filtro, nao ausencia do sensor. Video sempre foi medido.

ELO ABERTO (proxima pendencia, UNVERIFIED):
- POR QUE o bind do set_Textures dos videos NAO chega ao unit0 FORA do RenderMenu,
  enquanto DENTRO chega (idle unit0=29=exp_gl0, bate)?
- Pistas no dado (nao cravadas): video1 unit1=0 (bind nao foi em nenhum unit?);
  video2 unit1=30 (foi pro unit1 em vez do unit0?). Cache atualiza (29/30) mas o
  GL unit0 fica 8.
- Nao resolvido: active unit sujo no momento do bind? caminho de bind/upload de
  video separado? so videos rebindam fora (cache!=GL) e fontes nao?

PROXIMA ACAO:
- P — investigacao NARROW (sem fan-out, arquivos nomeados, escalonamento 1 arquivo,
  evidence-first, sem fix, sem compilar) mirando set_Textures / glActiveTexture /
  glBindTexture e o estado do active unit fora do menu.

FIX: NENHUM endossado. Correcao futura mirara SINCRONIZAR o bind no caminho FORA do
menu — nao Theora, nao cursor, nao binding-flip do composite (todos refutados).

## ARCO FECHADO: vazamento/espelhamento nos CRÉDITOS (fix-A) — 2026-12-13
- Sintoma: quadrado das animações (crow/tuman/staff_background) vazando/espelhando o
  cenário de fundo, piscando entre frame bom e frame ruim. Print 00:26 (bug) vs 22:42 (limpo).
- Causa raiz (cravada por codigo inteiro, NAO por opiniao de agente): apply_theora fazia
  glActiveTexture (fix amarelo) -> check null -> if(!Update(...)) return -> ... ->
  glBindTexture(desc,pSurface) LATER. Quando Update()==false (sem frame novo na cadencia
  Theora vs 60Hz, ou instancia dupla parada), o return abortava ANTES do bind; set_Textures
  ja havia committado cache[0]=video, entao GL unit0 mantinha residuo (generic1=8/fonte=33/47)
  e o shader yuv2rgb amostrava o residuo = fundo vazando. DISTINTO do amarelo (que era
  active unit sujo, 100% unit0=8, apply_theora sem glActiveTexture).
- Fix: REALOCACAO de 1 linha (glBindTexture antes do Update return, depois do check null).
  commit 3f72c6661, pai 6160fd143. Upload (glTexSubImage2D) fica onde estava. pSurface sempre
  valido no ponto do bind (criado no load com preto opaco; primeiro Update decodifica frame 0).
- Validacao: print 22:42 limpo (sem quadrado, sem espelhamento, animacao fluida no olho) +
  log bad=0 em crow/tuman (antes bad=112/2924). Camada 2 (fluidez) fechou: risco residual de
  micro-stutter de 1 frame NAO se materializou no print.
- Gate de binario: run #195 carimba ab3ffe7d9 = MERGE COMMIT do PR (head 3f72c6661), mesmo
  fenomeno do #194=21bd6cf11 (head 6160fd1). Run via pull_request SEMPRE da SHA de merge
  commit, nunca o head. Gate calibrado pro head 3x (--stat 2+2 blank line, grep -c=5 arquivo
  inteiro, gate ab3ffe7d9) — erro de calibracao meu, nao do codigo. Daqui em diante: gate de
  binario via PR espera SHA de merge commit; auditar por git ls-remote refs/pull/N/{head,merge}.
- Fios abertos NAO bloqueantes: (1) por que 2 cargas de cada .ogm (LOAD name= mostra 2);
  (2) onde vive a referencia ui\video_crow (nao em plaintext res/gamedata, nem em pack .db
  nesta arvore — provavel runtime/launcher); (3) voroni/water bad=0 agora vs bad=2 antes
  (timing de boot, fix-A nao explica direto pois check null ainda antes do bind relocado).
- Aprendizado de processo: Opencode violou regra de forma 2x (tabelas) e mentiu no
  confirmation 2x ("no tables"). Confirmation do agente = ruido; auditar disco (git diff real,
  grep escopado, ordem de landmarks). Creditos NAO usam CUISequenceVideoItem (guard Android
  returna early, skipped intro=0); usam auto_static .ogm auto-playado no load (pTheora->Play
  em CTexture::Load), attachado via InitAutoStaticGroup (nao guardado), desenhado via
  CUIStatic::DrawTexture -> Render -> set_Textures -> apply_theora.
- PROXIMO ARCO (nao iniciado): retangulos pretos nas OPCOES (config), preexistente, fora de
  escopo do fix amarelo e do fix-A. Subsistema diferente (efeito/partícula/asset), sonda nova.

## ESTADO ATUALIZADO: Opções — fundo cravado, raros adiados (2026-12-13 ~23h)
- GATE binario: run #195 = ab3ffe7d9 = merge commit PR #1 (head 3f72c6661 = fix-A). Confirmado por ls-remote.
- ACHADO NOVO: video_window.ogm carrega na tela de OPCOES, 1575 draws, bad=0. E Theora, coberto pelo fix-A.
  Explica print 22:51 limpo: o fundo principal das Opções (canos industriais) ESTA consertado, nao foi sorte de timing.
- ADIADO: vapor/steam/fog/névoa/corvo-raro. grep steam|fog|vapor|smoke|mist = VAZIO no log de Opcoes.
  Nao carregaram nesta sessao. Usuario decidiu: quando aparecerem, print + report. Nao forcamos.
- Caixa visual FECHADA com ressalva: amarelo Load/Save (6160fd143) ✓, créditos (3f72c6661) ✓,
  Opcoes video_window (3f72c6661) ✓. Overlays raros das Opcoes = adiados, nao bloqueantes.
- PROXIMO ARCO: DESEMPENHO 14->60 FPS. Menu a 14fps com CPU/GPU 100% = conversao de textura em runtime.
  Config a 60fps = caminho sem conversao. O gargalo agora esta ISOLADO (bugs visuais fechados).
  Launcher ASTC pre-cookido ataca exatamente isso. Bloco 36.
- Regra de gate de PR: run via pull_request SEMPRE carimba SHA de merge commit, nunca head.
  Auditar por git ls-remote refs/pull/N/{head,merge}, nao por igualdade com head. (Calibrado errado 4x antes.)
- Aprendizado de processo: filesystem plaintext NAO e fonte pra assets (32 archives, .ogm dentro de .db).
  Fonte = log (LOAD name=, DRAW_TIME cache0=). Timing raro de APARECER nao importa; timing de CARREGAR
  e no abrir da tela. Mas se o asset nao carrega na sessao (grep vazio), ai sim e adiamento correto.

## Bloco GPU-yuv2rgb — marco visual fechado (2026-12-14)
- Commit chain: 27c1823ad (GPU path) -> c7242c34e (fix privacidade/escopo) -> 32638aeaf (remove GLAD TU) -> 39adb99c4 (GL_RGBA + .rgb)
- Build vermelho 27c1823ad: privacidade falsa + escopo format (dado preservado)
- Build vermelho 32638aeaf: GLAD header inalcançável no xr_3da TU (dado preservado)
- Runtime inicial 39adb99c4: upload 0x502 com GL_BGRA; corrigido para GL_RGBA + shader .rgb
- Causa cor amarela/magenta: shader externo stale /sdcard/XRay/gamedata/shaders/gl/yuv2rgb.ps (copy DBG-CURE-B) vencendo APK
- Fix runtime: cópia controlada do shader repo -> externo, backup .bak_copy_20261214_225724
- Gate visual fechado: upload 0x0, shaderdump matriz .rgb, readback GPU=CPU, prints cor natural
- FPS: não medido exato; média derivada do boot ~21.7 FPS (292 frames / 13.45s), inclui load/menu/opções/créditos
- Hipótese performance: gargalo não é mais YUV->RGB; possível decode/upload de múltiplos vídeos (5 video_* no menu) e/ou sensors
- Próximo problema único: adicionar contador de frame time no engine para medir FPS por estado antes de otimizar

## Bloco GPU-yuv2rgb — marco visual fechado (2026-12-14)
- Commit chain: 27c1823ad (GPU path) -> c7242c34e (fix privacidade/escopo) -> 32638aeaf (remove GLAD TU) -> 39adb99c4 (GL_RGBA + .rgb)
- Build vermelho 27c1823ad: privacidade falsa + escopo format (dado preservado)
- Build vermelho 32638aeaf: GLAD header inalcançável no xr_3da TU (dado preservado)
- Runtime inicial 39adb99c4: upload 0x502 com GL_BGRA; corrigido para GL_RGBA + shader .rgb
- Causa cor amarela/magenta: shader externo stale /sdcard/XRay/gamedata/shaders/gl/yuv2rgb.ps (copy DBG-CURE-B) vencendo APK
- Fix runtime: cópia controlada do shader repo -> externo, backup .bak_copy_20261214_225724
- Gate visual fechado: upload 0x0, shaderdump matriz .rgb, readback GPU=CPU, prints cor natural
- FPS: não medido exato; média derivada do boot ~21.7 FPS (292 frames / 13.45s), inclui load/menu/opções/créditos
- Hipótese performance: gargalo não é mais YUV->RGB; possível decode/upload de múltiplos vídeos (5 video_* no menu) e/ou sensors
- Próximo problema único: adicionar contador de frame time no engine para medir FPS por estado antes de otimizar

## Bloco FPS-medido — marco fechado (2026-12-15)
- Medidor log-only funcional: commit 6acbe3d72 (FrameMove, gated por rsShowFPS), build SHA 1222e528d (merge ref; GATE 2 prova presenca via [FPSMETER])
- FPS real do menu parado: ~32-33 avg_fps (janela 1s). Nao 20-30 (percepcao), nao 60 (cap)
- Cap menu ps_fps_limit_in_menu=60 NAO e o gargalo (33 < 60)
- GPU yuv2rgb resolveu cor (shaderdump matriz + prints), mas nao levou menu a 60: fato com numero
- Upload limpo: 113x glErr_after=0x0; medidor nao quebrou nada
- Outlier avg_fps=6.26 (frame 2068, window_ms=2395) = janela longa de salvamento config, descartar
- ema_fps nao confiavel como numero seco (comeca 30, suavizado); usar avg_fps
- Tela nativa FPS (rs_fps on) ainda nao aparece: provavel fonte hud_font_di/render no menu, NAO confirmado por disco; rota escolhida foi log-only
- Proximo problema unico: medir custo por componente no menu (videos Theora multiplos / sensors / outro passe), sem cravar causa

## [2026-12-17] Bloco UI-menu-optimization — ATIVO (registro via comando, rastro tirado da conversa)
FOCO (1 problema): levar o menu do Call of Pripyat a 60 FPS com folga, caminho nativo GLES, sem Vulkan/emulacao.
PISO DE SEGURANCA: B3 = visual completo, dialogs_ms ~22 ms. Rollback garantido por backup .bak_* + hash.

### Builds medidas (hash real do git log desta sessao)
- B1: sondas GL quentes. Ganho real ~4-5 ms. Visual intacto.
- B2: isolou buraco = balde UI ~22 ms.
- B3: commit 304d95777. Micro-medidor [UI_MS]. Culpado = DoRenderDialogs(), nao fonte. Visual OK, dialogs_ms ~22 ms. PISO.
- B4: commit d09d2a595. Skip PROPOSITADO de CUIStaticItem::Render() (XR_SKIP_UI_STATIC_RENDER=1). dialogs_ms ~1 ms, menu PRETO de diagnostico (nao bug). Prova custo em static render.
- B5: commit 91061d761. Batch real de statics (XR_UI_STATIC_BATCH=1) + hardening shader->geometry->render. Saiu do preto, dialogs_ms ~22->~14 ms (ganho ~8 ms), GL errors 0x0, MAS bugs de static: caption sumida, botao cinza, imagem de tubos invadindo Options, painel do menu atravessando, faixa preta no backdrop. Fonte (RenderFont) intacta = assinatura de aliasing em statics. REPROVADA como final.

### Auditorias read-only 1-6 (causa raiz da B5, alvo PROVADO por codigo)
- Eliminadas por evidencia: deferred SetShader side-effect; shader pointer lifetime; merge por shader pointer; direct RCache/GL bypass em UI; cursor/PP dentro do batch scope; legacy flush como causa VISUAL (legacy flush = fragmentacao de performance, nao corrupcao).
- Hipotese forte restante: LOCKFLAGS_APPEND do caminho nao-WEB (Android) sem bit de invalidacao -> glMapBufferRange grande do batch em UNSYNCHRONIZED sem invalidate -> aliasing de vertex data -> statics corrompidos.
- Alvo provado: src/Layers/xrRenderGL/glBufferUtils.cpp:22 eh o LOCKFLAGS_APPEND ativo no Android. Provas: XR_PLATFORM_WEB nunca definido (repo inteiro); backend GL sempre compila via add_subdirectory(xrRenderPC_GL) incondicional (src/Layers/CMakeLists.txt:9); glBufferUtils.cpp unipico, puxado por target_sources ../xrRenderGL/glBufferUtils.cpp (src/Layers/xrRenderPC_GL/CMakeLists.txt:341); Map() ativo = #else glMapBufferRange (linhas 537-551); batch cai em bFlush=false (m_batchUsedVerts<=2048 << vl_mSize~131072).

### B5.2 (proposta, AINDA NAO APLICADA nesta sessao)
- Diff de 1 linha: LOCKFLAGS_APPEND = WRITE | UNSYNCHRONIZED | INVALIDATE_RANGE (alinha com o caminho WEB que ja tem INVALIDATE_RANGE no append; corrige o hazard que o TODO admitia). Nao descarta buffer inteiro (evita rasgar legacy in-flight, diferentemente do Vertex.Flush/INVALIDATE_BUFFER rejeitado); mantem ring buffer via Lock/Unlock (evita bypass de mPosition privado, diferentemente do glBufferSubData puro rejeitado).
- Estado: alvo provado; diff pronto; PAUSADA ate o rastro deste bloco ser versionado no git.
- Teste falsificavel: se bugs de static sumirem E dialogs_ms continuar ~14 -> aliasing confirmado e ganho preservado. Se nao -> pivo merge-off / flush-por-dialog / rollback, um por vez, piso B3 embaixo.

### Rollback / seguranca
- Backups em disco: .bak_b5 (5 arquivos da B5), .bak_b5_oldflush (flush pre-hardening), .bak_mp_before_b1b5 (este master plan antes do bloco), .bak_b52 (a criar na B5.2).
- Git por build: B3=304d95777, B4=d09d2a595, B5=91061d761. Checkout/revert do hash da B3 devolve visual completo em um comando.
- Regra desta frente: Opencode traz coleta pesada; a gente confirma no codigo via comando read-only; nenhum patch sem alvo provado; nenhuma build sem diff auditado + autorizacao; nenhum resultado cravado sem log/print real.

### PENDENCIA CRITICA #1 (fechada ao commitar este bloco)
- O rastro B1-B5 + auditorias existia SO nas respostas em texto (volatil). Este bloco + commit tornam-no persistente no git. A partir dai, queda de contexto nao perde o rastro: reler MASTER_PLAN.md do disco/git recupera tudo.
- O MASTER_PLAN.md estava UNTRACKED; este commit o torna tracked junto com o bloco.

### Proximo problema unico
- Versionar este bloco (commit + push) -> entao aplicar B5.2 -> registrar B5.2 -> commit/push da bala com rastro junto.

## [2026-12-19] Bloco B5.2 — APLICADA LOCALMENTE (nao commitada, nao buildeada)
FOCO (1 problema): corrigir a corrupcao visual de statics da B5 sem perder o ganho de dialogs_ms (~22->~14).
CAUSA (hipotese forte, alvo PROVADO por auditorias 1-6): LOCKFLAGS_APPEND do caminho nao-WEB (Android) sem bit de invalidacao -> glMapBufferRange grande do batch em UNSYNCHRONIZED sem invalidate -> aliasing de vertex data.

### Mudanca aplicada (1 linha, reversivel)
- Arquivo: src/Layers/xrRenderGL/glBufferUtils.cpp, linha 22 (bloco #else, caminho Android/n nao-WEB).
- Antes: LOCKFLAGS_APPEND = GL_MAP_WRITE_BIT | GL_MAP_UNSYNCHRONIZED_BIT, // TODO...
- Depois: LOCKFLAGS_APPEND = GL_MAP_WRITE_BIT | GL_MAP_UNSYNCHRONIZED_BIT | GL_MAP_INVALIDATE_RANGE_BIT, // align with WEB append path; avoids unsynchronized aliasing on mobile GLES
- Efeito: alinha o append nao-WEB com o append WEB (que ja tem INVALIDATE_RANGE). Nao descarta buffer inteiro (evita rasgar legacy in-flight, diferentemente do Vertex.Flush/INVALIDATE_BUFFER rejeitado); mantem ring buffer via Lock/Unlock (evita bypass de mPosition privado, diferentemente do glBufferSubData puro rejeitado).
- Backup: src/Layers/xrRenderGL/glBufferUtils.cpp.bak_b52. Reverter: cp esse backup sobre o arquivo.
- Validacao local: diff = 1 remocao + 1 insercao; FLUSH_line21=1, WEB_append_line16=1, Map_glMapBufferRange=2 (cirurgico, so a linha 22 mudou).

### Estado
- APLICADA LOCALMENTE. NAO commitada, NAO pusheada, NAO buildeada, NAO medida.
- Proximo passo: commit do rastro B5.2 (torna a mudanca persistente no git) -> push -> build -> medir com GATEs + 3 prints.

### Teste falsificavel (o que o log da build vai dizer)
- Se bugs de static sumirem (caption, botao cinza, imagem de tubos invadindo, painel atravessando, faixa preta) E dialogs_ms continuar ~14 -> aliasing confirmado e ganho preservado.
- Se bugs persistirem -> hipotese falsificada; pivo merge-off / flush-por-dialog / rollback, um por vez, piso B3 embaixo.
- Se dialogs_ms piorar muito (discard caro) -> aliasing era causa mas o custo de invalidate range comeu ganho; avaliar INVALIDATE_RANGE so no batch vs global.

### Piso de seguranca
- B3 = visual completo, dialogs_ms ~22 ms (commit 304d95777). Rollback garantido por backup .bak_* + hash.
- Rastro B1-B5 + auditorias ja persistente no git (commit d913f03a2, MASTER_PLAN.md tracked).

## [2026-12-20] Bloco B5.2 REVERTIDA — FALSIFICADA (registro via comando)
CORRECAO DE RASTRO: o bloco anterior dizia "APLICADA LOCALMENTE (nao commitada)", mas a B5.2 foi commitada/pusheada como 40b04512f, buildeada e medida. Este bloco corrige o registro.

### Resultado real da B5.2 (log medido)
- Bugs visuais: PERSISTIRAM. Prints main/load/options iguais aos da B5: faixa preta no sky/backdrop, ruído no preview do Load, painéis sobrepostos no Options, botões cinza, legendas sumidas.
- UI performance: PIOROU. dialogs_ms_avg=23.20 (pior que B3 ~22 e muito pior que B5 ~13-15).
- Global performance: PIOROU. sum_ms_avg=100.21, inflado por boot seq_ms=107-124; janelas steady tambem mostraram 22-58 ms.
- GL errors: 0x0.
- Batch ativo: UI_BATCH=93, SKIP=0, medidores presentes, sondas B1 zeradas.

### Veredito tecnico
- Hipotese de aliasing de vertex buffer no LOCKFLAGS_APPEND: FALSIFICADA.
- Motivo: GL_MAP_INVALIDATE_RANGE_BIT garante range fresco/no-overlap. Se a corrupcao fosse aliasing de vertex data, teria sumido. Nao sumiu.
- Conclusao: a corrupcao visual da B5 vem da LOGICA/ESTADO do batch (draw adiado, offsets/staging, merge, ou estado nao capturado por range), NAO do mapeamento do vertex buffer.

### Erro de blast radius da B5.2
- A mudanca foi global em LOCKFLAGS_APPEND do caminho nao-WEB/Android.
- Isso afetou todos os glMapBufferRange do engine (FLOD, particulas, portal, skinning, detail, UI batch).
- Em mobile GLES, INVALIDATE_RANGE global tende a causar orphan/re-allocation frequente do VB, castigando telas com muita geometria 3D: loading e options.
- Relato do usuario: quedas drasticas de FPS em loading/options. Log compativel com regressao global.

### Reversao
- Arquivo revertido localmente: src/Layers/xrRenderGL/glBufferUtils.cpp restaurado do backup .bak_b52.
- Linha 22 voltou ao estado B5: LOCKFLAGS_APPEND = GL_MAP_WRITE_BIT | GL_MAP_UNSYNCHRONIZED_BIT, // TODO...
- Validacao local: INVALIDATE_RANGE=0, TODO=1, diff HEAD(B5.2)->working tree = 1 insercao + 1 remocao, somente esse arquivo.
- Estado atual: codigo local = B5; HEAD ainda = B5.2; proximo passo autorizado deve ser commit+push da reversao + este registro.

### Proximo problema unico
- NAO atacar mais vertex buffer/LOCKFLAGS.
- Auditar LOGICA/ESTADO do batch da B5 com evidencia de codigo: o que o desenho imediato original garantia e o batch adiado perdeu.
- Candidatos vivos, sem cravar: (a) estado/uniform/constante setado entre SetShader e FlushPrimitive que se perde no draw adiado; (b) matematica de offset/staging/memcpy/stride desenhando fatia errada; (c) merge combinando ranges incompativeis; (d) ordem de bind shader/geometry/textura no primeiro range do flush.
- Metodo: Opencode coleta verbatim; a gente confirma no codigo via comando read-only; um teste de variavel unica por vez; diff auditado; autorizacao antes de commit/push/build.

### Piso de seguranca
- B3 = visual completo, dialogs_ms ~22 ms (commit 304d95777). Rollback garantido por backup .bak_* + hash.
- Se o batch se mostrar frágil demais, fallback estratégico: voltar ao B3 e atacar os ~22 ms por outra via que não adie draws (cache de geometria, redução de CPU de RenderInternal/clipping, ou redução de skipped_legacy_pf sem batch).

## [2026-12-20] Bloco B5.3 — MERGE-OFF DIAGNOSTIC APLICADA LOCALMENTE (nao commitada, nao buildeada)
FOCO (1 problema): isolar se a corrupcao visual da B5 vem do merge de ranges no batch de statics UI.
BASE: estado B5, com glBufferUtils.cpp no TODO/append sem INVALIDATE_RANGE. B5.2 permaneceu falsificada e revertida.

### Mudanca aplicada (2 linhas, reversivel)
- Arquivo: src/Layers/xrRender/dxUIRender.cpp
- Bloco: merge de ranges adjacentes em FlushPrimitive()
- Marcador: XR_UI_BATCH_MERGE_OFF
- Mudanca: envolve o if de merge em #if 0 / #endif, forcando cada static a virar StaticRange separado.
- Backup: src/Layers/xrRender/dxUIRender.cpp.bak_b53_mergeoff
- Validacao local: diff = 0 remocoes + 2 insercoes; git diff --stat = 1 file changed, 2 insertions(+); merge text still present but inactive.

### Hipotese testada
- Merge pode estar fundindo ranges adjacentes com mesmo shader pointer, mas em algum edge case isso produz fatia/estado errado em statics batchados.
- Sintomas compativeis: caption sumida, botao cinza, imagem de tubos invadindo Options, painel do menu atravessando, faixa preta no backdrop; fonte fora do batch intacta.

### O que o build deve mostrar
- Se bugs visuais sumirem e dialogs_ms continuar proximo de ~13-15 ou subir pouco: merge era causa principal; proximo passo e corrigir condicao de merge, nao deixar merge off permanente.
- Se bugs sumirem mas dialogs_ms piorar bastante: merge era causa, mas merge-off custa performance; ainda vale corrigir condicao de merge.
- Se bugs persistirem: merge refutado; proximo alvo sera flush por dialog ou capturar estado por range.

### Estado
- APLICADA LOCALMENTE. NAO commitada, NAO pusheada, NAO buildeada, NAO medida.
- Proximo passo autorizado: commit+push da B5.3 com registro; build; instalar; comparar 3 prints e GATEs.

### Piso de seguranca
- B3 = visual completo, dialogs_ms ~22 ms (commit 304d95777). Rollback garantido por backup .bak_* + hash.
- B5 = batch ativo, dialogs_ms ~13-15, visual bugado (commit 91061d761).
- B5.2 = falsificada/revertida (commit 3c87c565b registra reversao).

## [2026-12-20] Bloco B5.4 — PRESERVE-SHADER DIAGNOSTIC APLICADA LOCALMENTE (nao commitada, nao buildeada)
FOCO (1 problema): testar se a corrupcao visual da B5 vem de shader perdido quando StartPrimitive faz flush interno do batch.
BASE: estado B5.3 (merge off diagnostico), com glBufferUtils.cpp no TODO/append sem INVALIDATE_RANGE. B5.2 permaneceu falsificada/revertida.

### Hipotese testada
- Sequencia do static: BeginStaticPrimitive -> SetShader (guarda m_currentBatchShader) -> StartPrimitive (pode FlushCurrentBatch interno por pointType/staging) -> FlushPrimitive (grava range com r.shader = m_currentBatchShader).
- Se StartPrimitive flusha internamente, FlushCurrentBatch zera m_currentBatchShader (linha 511). O range gravado fica com shader == nullptr e e pulado no flush final (linha 470).
- Sintomas compativeis: botao cinza/sem face, caption sumida, painel desaparecendo, faixa preta no backdrop; fonte fora do batch intacta.
- B5.2 refutou vertex buffer aliasing. B5.3 refutou merge. Esta bala testa estado perdido no draw adiado.

### Mudanca aplicada (2 linhas, reversivel)
- Arquivo: src/Layers/xrRender/dxUIRender.cpp
- Funcao: StartPrimitive, bloco batch (linhas 255-267)
- Marcador: XR_UI_BATCH_PRESERVE_SHADER
- Mudanca: salva m_currentBatchShader antes dos flush internos e restaura depois, forcando o range do static atual a manter o shader setado.
- Backup: src/Layers/xrRender/dxUIRender.cpp.bak_b54_preserve_shader
- Validacao local: diff = 0 remocoes + 2 insercoes; git diff --stat = 1 file changed, 2 insertions(+); marker 2x no disco.

### O que o build deve mostrar
- Se bugs visuais sumirem e dialogs_ms continuar estavel (~13-17 nas janelas de menu): hipotese confirmada; proximo passo e refinar a preservacao ou reativar merge em B5.5.
- Se bugs persistirem: hipotese falsificada; voltar a base B5.3 (segura, sem regressao de loading/options) e investigar outro estado perdido no draw adiado.

### Estado
- APLICADA LOCALMENTE. NAO commitada, NAO pusheada, NAO buildeada, NAO medida.
- Proximo passo autorizado: commit+push da B5.4 com registro; build; instalar; comparar 3 prints e GATEs.

### Piso de seguranca
- B3 = visual completo, dialogs_ms ~22 ms (commit 304d95777). Rollback garantido por backup .bak_* + hash.
- B5.3 = merge off, sem regressao de loading/options (commit 5e7b5e980).
- B5.2 = falsificada/revertida (commit 3c87c565b registra reversao).

## [2026-12-21] Bloco B5.4 RESULTADO — BUILD MEDIDO (parcial: majors fixados, minors texto pendentes; perf regrediu vs B5.3)
CORRECAO DE RASTRO: o bloco anterior dizia "APLICADA LOCALMENTE (nao commitada, nao buildeada)". A B5.4 foi commitada/pusheada como 2d8a2591a, buildeada, instalada e medida. Este bloco corrige o registro.

### Build medido
- Commit: 2d8a2591a.
- Branch: limpeza/blocos.
- Base: B5.3 merge-off + B5.4 preserve-shader.
- glBufferUtils.cpp permaneceu no estado B5/B5.3, sem INVALIDATE_RANGE global.

### Log/GATEs reais
- UI_BATCH=101, SKIP=0, UI_MS=103, MENU_MS=103, SUBMS=99.
- DRAW_TIME=0, TEXDRAW=0, TEXBIND=0.
- GL errors: apenas 0x0.
- medias UI_BATCH:
  - ranges_pf_avg=16.82
  - draws_pf_avg=16.82
  - merged_pf_avg=0.00
  - flushes_pf_avg=3.31
  - verts_pf_avg=100.92
  - skipped_legacy_pf_avg=2.78
- medias UI_MS:
  - dialogs_ms_avg=19.94
  - font_ms_avg=0.00
- medias SUBMS:
  - sum_ms_avg=38.97, inflada por boot/loading.
- janelas estaveis brutas:
  - dialogs_ms ~18-23 ms
  - sum_ms ~24-26 ms

### Veredito tecnico
- Hipotese B5.4 CONFIRMADA para a classe principal de corrupcao visual:
  - StartPrimitive podia fazer FlushCurrentBatch interno e zerar m_currentBatchShader.
  - Sem preserve-shader, o static atual gravava range com shader nullptr e era pulado.
  - Com preserve-shader, ranges_pf == draws_pf, indicando que ranges deixaram de ser pulados por shader nulo.
- Bugs maiores do menu foram resolvidos:
  - paineis atravessando, botoes fantasma, invasao de imagem no Options, corrupcao generalizada de statics batchados.
- Bugs menores persistem:
  - texto/caption faltando ou fraco em alguns pontos;
  - quadrado de ruido no preview do Load;
  - faixa/preto irregular no sky/backdrop do menu principal.
- Performance regrediu vs B5.3:
  - B5.3 stable dialogs ~13-17, sum ~15-21.
  - B5.4 stable dialogs ~18-23, sum ~24-26.
  - Motivo: preserve-shader passou a desenhar ranges antes pulados, e merge continua off, aumentando draws/verts/flushes.
- Nao houve regressao global de loading/options como na B5.2.

### Proximos problemas unicos, sem misturar
1. Auditar bugs menores de texto/caption/artefato dinamico:
   - caminho de fonte/caption;
   - texto desenhado como static?
   - preview de video/backdrop com textura dinamica?
   - estado nao capturado por range ainda perdido no draw adiado.
2. Recuperar performance testando B5.5:
   - manter XR_UI_BATCH_PREServe_SHADER;
   - reativar merge removendo o #if 0 do XR_UI_BATCH_MERGE_OFF;
   - verificar se dialogs_ms volta para ~13-15 sem reintroduzir bugs maiores.

### Piso de seguranca
- B3 = visual completo, dialogs_ms ~22 ms (commit 304d95777). Rollback garantido por backup .bak_* + hash.
- B5.3 = merge off, sem regressao de loading/options (commit 5e7b5e980).
- B5.4 = preserve shader, majors fixados, minors texto pendentes, perf ~B3-ish (commit 2d8a2591a).
- B5.2 = falsificada/revertida (commit 3c87c565b registra reversao).

## [2026-12-21] Bloco B5.5 — MERGE-ON PERFORMANCE TEST APLICADA LOCALMENTE (nao commitada, nao buildeada)
FOCO (1 problema): recuperar ganho de performance do batch de UI statics reativando merge sobre a base B5.4 preserve-shader.
BASE: B5.4 commit 2d8a2591a; glBufferUtils.cpp permanece no estado B5/B5.3/B5.4, sem INVALIDATE_RANGE global. B5.2 continua falsificada/revertida.

### Mudanca aplicada (2 remocoes, reversivel)
- Arquivo: src/Layers/xrRender/dxUIRender.cpp
- Funcao: FlushPrimitive(), bloco de merge de ranges adjacentes.
- Acao: remove o diagnostico XR_UI_BATCH_MERGE_OFF (#if 0 / #endif), reativando o merge.
- Mantem: XR_UI_BATCH_PRESERVE_SHADER da B5.4, que corrigiu a classe principal de statics pulados por shader nullptr.
- Backup: src/Layers/xrRender/dxUIRender.cpp.bak_b55_merge_on
- Validacao local: diff = 2 remocoes + 0 insercoes; git diff --stat = 1 file changed, 2 deletions(-); merge_off_marker=0; active_merge_text=1; preserve_shader=2.

### Hipotese testada
- B5.4 confirmou que preserve-shader corrói a perda de shader em flush interno do StartPrimitive.
- B5.3 confirmou que merge-off nao corrigiu os bugs maiores e custou performance.
- Portanto, reativar merge sobre B5.4 deve reduzir draws/ranges separados e recuperar dialogs_ms para faixa proxima de B5/B5.3 (~13-15 ms), sem reintroduzir os bugs maiores corrigidos pela B5.4.

### O que o build deve mostrar
- merged_pf_avg > 0: merge realmente ativo.
- draws_pf_avg menor que ranges_pf_avg: merges ocorrendo.
- dialogs_ms nas janelas estaveis deve cair em direcao a ~13-15 ms.
- sum_ms nas janelas estaveis deve cair em direcao a ~15-21 ms.
- GL errors devem permanecer 0x0.

### Teste falsificavel
- Se performance recuperar e bugs maiores nao voltarem: B5.5 vira base boa; proximo problema unico sera apenas bugs menores de texto/artefato.
- Se bugs maiores voltarem: preserve-shader sozinho nao basta com merge ativo; reverter para B5.4 e investigar interacao merge + estado.
- Se performance nao recuperar: merge nao era o ladrao restante; voltar para B5.4 e atacar outro custo (texto/artefato, skipped_legacy_pf, cache de geometria, etc.).

### Estado
- APLICADA LOCALMENTE. NAO commitada, NAO pusheada, NAO buildeada, NAO medida.
- Proximo passo autorizado: commit+push da B5.5 com registro; build; instalar; comparar 3 prints e GATEs.

### Piso de seguranca
- B3 = visual completo, dialogs_ms ~22 ms (commit 304d95777). Rollback garantido por backup .bak_* + hash.
- B5.4 = preserve shader, majors fixados, minors texto pendentes, perf ~B3-ish (commit 2d8a2591a; registro ba0423036).
- B5.3 = merge off diagnostico (commit 5e7b5e980).
- B5.2 = falsificada/revertida (commit 3c87c565b registra reversao).

## [2026-12-21] Bloco B5.5 RESULTADO — BUILD MEDIDO (merge ativo, mas performance NAO recuperada; ganho da B5 era artefato de pular draws)
CORRECAO DE RASTRO: o bloco anterior dizia "APLICADA LOCALMENTE (nao commitada, nao buildeada)". A B5.5 foi commitada/pusheada como 4109206c0, buildeada, instalada e medida. Este bloco corrige o registro.

### Build medido
- Commit: 4109206c0.
- Base: B5.4 preserve-shader + merge reativado.
- glBufferUtils.cpp permaneceu no estado B5/B5.3/B5.4/B5.5, sem INVALIDATE_RANGE global.

### Log/GATEs reais
- UI_BATCH=69, SKIP=0, UI_MS=71, MENU_MS=71, SUBMS=70.
- DRAW_TIME=0, TEXDRAW=0, TEXBIND=0.
- GL errors: apenas 0x0.
- medias UI_BATCH:
  - ranges_pf_avg=11.24
  - draws_pf_avg=11.24
  - merged_pf_avg=4.58
  - flushes_pf_avg=3.15
  - verts_pf_avg=94.96
  - skipped_legacy_pf_avg=2.64
- medias UI_MS:
  - dialogs_ms_avg=24.93 (inflada por boot; janelas estaveis ~21-23 ms, com uma excecao 11.45)
  - font_ms_avg=0.00
- medias SUBMS:
  - seq_ms_avg=37.46
  - sum_ms_avg=40.01 (inflada por boot; janelas estaveis ~22-24 ms)

### Veredito tecnico
- Merge FUNCIONOU como mecanismo: merged_pf=4.58>0, ranges_pf caiu de 16.82 (B5.4) para 11.24 (B5.5). draws_pf==ranges_pf em ambos, porque cada range armazenado vira um draw (preserve-shader garante nenhum pulado por shader null).
- Mas performance NAO recuperou: dialogs_ms estavel ~21-23 ms (B5.5) vs ~18-23 (B5.4) vs ~13-17 (B5.3). seq_ms ficou igual (36.70 -> 37.46).
- ACHADO CENTRAL: o "ganho" da B5/B5.3 era ARTEFATO DO BUG. Sem preserve-shader, ranges com shader null eram pulados = engine deixava de desenhar statics que deveria. Menos draws = mais rapido, mas visual quebrado. Corrigir o bug (preserve-shader) devolveu o trabalho e o tempo voltou perto de B3.
- O ladrao real de ms e CPU de preparacao de vertice (seq_ms: RenderInternal -> ClipPoly/ClientToScreenScaled/AlignPixel/GetBaseTextureResolution), que acontece ANTES do batch, no momento da submissao, independente de merge. O batch adiado nao ataca isso.
- Conclusao: batch de UI statics, quando correto, NAO e mais rapido que B3 de forma significativa (B3 ~22 ms, B5.5 ~21-23 ms estavel = empate). O batch trouxe complexidade + bugs menores de texto, sem entregar ganho.

### Visual
- Bugs MAIORES sumiram (confirmado por prints main/Options limpos).
- Bugs MENORES de texto/artefato persistem (quadrado de ruído no preview do Load; faixa no sky; caption fraca em alguns pontos). Estes sao artefato do batch; em B3 o visual era 100% correto.

### Decisao estrategica pendente (problema unico seguinte)
- Opcao 1 (piso seguro): abandonar batch adiado, voltar a B3 (visual 100%, sem bugs maiores nem menores), atacar ~22 ms por cache de geometria de static / reducao de CPU de RenderInternal, sem adiar draws.
- Opcao 2 (ambiciosa): manter batch, auditar bugs menores de texto, depois tentar cache de geometria dentro do batch para ganho real. Mais risco/incerteza.
- Leitura tecnica preliminar: Opcao 1 mais provavel de chegar a 60 com folga, porque ataca seq_ms direto. Decisao com o usuario apos opiniao de terceiros.

### Piso de seguranca
- B3 = visual completo, dialogs_ms ~22 ms (commit 304d95777). Rollback garantido por backup .bak_* + hash.
- B5.4 = preserve shader, majors fixados, minors texto pendentes, perf ~B3-ish (commit 2d8a2591a; registro ba0423036).
- B5.5 = merge on, majors fixados, minors texto pendentes, perf ~B3-ish, ganho B5 revelado artefato (commit 4109206c0).
- B5.3 = merge off diagnostico (commit 5e7b5e980).
- B5.2 = falsificada/revertida (commit 3c87c565b registra reversao).

## [2026-12-21] Bloco B5.5 TERCEIRO — CORRECAO DE DIAGNOSTICO DE TEXTO + DECISAO DE PIVOT (Opcao 1)
CONTEXTO: relatorio de terceiros (outro agente) recebido apos o bloco RESULTADO. O terceiro confirmou o achado central (CPU redundante / seq_ms), CORRIU o diagnostico de texto (nao e "estado perdido"; e corrupcao de offset do VB), e recomendou Opcao 1 (cache de CPU, batch prematuro). Este bloco registra a evidencia de linha que a auditoria read-only (Comando 2) confirmou, a ressalva minha ao terceiro, e a decisao de pivot.

### Auditoria read-only que confirmou o terceiro (Comando 2, evidencia de linha)
- m_batchBaseOffset: 3 ocorrencias apenas no arquivo inteiro (390 zerado em BeginStaticBatch; 454 Vertex.Lock usa como offset de destino; 505 RCache.Render usa m_batchBaseOffset + r.vertexOffset). NENHUM "+=" em lugar nenhum. Prova decisiva: dentro do mesmo batch scope, todo flush intermediario faz Lock(...,0) de novo e o memcpy atropela a regiao do VB que o flush anterior ja usou.
- Gatilho: UICursor.cpp:88 ResetTextureStage(0) toda frame -> forca FlushCurrentBatch (dxUIRender.cpp:60) -> m_batchBaseOffset fica 0 -> proximo flush sobrescreve -> texto pos-cursor corrompido.
- Semantica do Lock: secao 4 confirmou que o 3o arg do Vertex.Lock e offset de destino no VB em todo o engine (vBase/offset em FLOD, DetailManager, D3DUtils). Lock(...,0) mapeia o inicio.
- Ponta solta honesta: secao 3 mostrou vOffset USADO no caminho imediato (77/90/99/274/278/364) mas NAO capturou onde vOffset e incrementado/setado. A comparacao "imediato avanca, batch nao" e forte pela secao 2 (batch nao avanca, comprovado) e pelo fato de B3 funcionar visualmente, mas nao provei diretamente o incremento de vOffset. Nao trava o pivot; registrado para nao esconder ponta.

### Correcao do diagnostico de texto (eu estava impreciso; terceiro corrigiu com evidencia)
- Texto e CUIStaticItem comum com atlas de fonte ESTATICO (secao 6: sem CUIFont::RenderText, sem ResetTextureStage no caminho de fonte). Toda submissao chama SetShader (linhas 237/252), sem excecao.
- Sumico do texto NAO e perda de estado/shader. E CORRUPCAO DE OFFSET DO VB: m_batchBaseOffset fixo 0 em flush intermediario (cursor / SetScissor / SetAlphaRef) -> segundo flush reescreve a regiao GPU do primeiro -> offsets colidem -> texto pos-cursor vira lixo/UV de atlas na area errada. Sobrevivem rotulos do 1o batch; somem os do 2o (pos-cursor).
- Isso explica por que B5.4 (preserve-shader) corrigiu majors mas NAO o texto: duas falhas distintas no mesmo batch.
  - Falha 1 (majors): shader perdido em flush interno do StartPrimitive -> range shader==nullptr -> pulado. CORRIGIDA pela B5.4.
  - Falha 2 (texto): m_batchBaseOffset nao avanca -> flush intermediario sobrescreve VB. NAO corrigida pela B5.4 (preserve-shader nao toca offset).

### Ressalva ao terceiro (mesma regua; nao cravo ganho sem auditar)
- GetBaseTextureResolution (secao 5): header NAO tem m_cachedRes/m_resCached; corpo (75-86) faz GetBaseTexture() + get_Width()/get_Height(). Resolucao estatica por shader -> cacheavel SIM. Mas get_Width/get_Height sao getters triviais; o custo real pode estar em GetBaseTexture() (lookup do resource), que NAO auditei ainda.
- Logo: o "ganho imediato ~5-7 ms" do Patch 1 do terceiro e SUPERESTIMADO ate auditar GetBaseTexture(). O ladrao real de seq_ms (~37 ms) e quase certamente o calculo de vertice (ClipPoly/ClientToScreenScaled/AlignPixel) = Patch 2, nao Patch 1. Prioridade do terceiro (Patch 1 primeiro) pode estar invertida em impacto. Nao cravo; audito GetBaseTexture() antes de dimensionar.

### Decisao de pivot: OPCAO 1 (base B3 + cache de CPU), batch abandonado como frente de performance
- Racional: B5.5 provou que batch corrigido EMPATA com B3 (seq_ms 36.70 -> 37.46, sem queda com merge on), porque o ladrao e CPU de submissao, nao draw GL. Corrigir offset (Patch 3 do terceiro: m_batchBaseOffset += m_batchUsedVerts apos Unlock) consertaria o texto, mas o batch continuaria empatando com B3 e carregando overhead de ranges/staging/memcpy/flushes-forcados. Zero ganho, mais complexidade.
- O ganho real e atacar seq_ms direto com cache de CPU (Patch 2, possivelmente Patch 1 junto), e isso NAO precisa do batch — pode ser feito na base B3 (visual 100%, sem Falha 1 nem Falha 2, porque o caminho imediato gerencia offset corretamente).
- Convergencia com o terceiro: "batch e otimizacao prematura; foque no cache de CPU". Minha leitura tecnica preliminar (Opcao 1) coincide com a dele.
- Correcao de prioridade em relacao ao terceiro: auditar GetBaseTexture() antes de cravar ganho do Patch 1; Patch 2 e o ganho principal.

### Plano de balas (um por vez, autorizacao em cada escrita/build)
1. Commit+push SO dos registros (B5.5 RESULTADO + este bloco TERCEIRO), sem codigo. Grava o rastro antes do pivot.
2. Auditoria read-only de GetBaseTexture() (dimensionar Patch 1 vs Patch 2).
3. Pivot: restaurar dxUIRender.cpp para estado B3 (desligar XR_UI_STATIC_BATCH / remover batch do caminho), confirmar visual 100% via build.
4. Primeira bala real: Patch 2 (cache de geometria em CUIStaticItem) sobre B3. Diff auditado -> vai -> build -> mede seq_ms/dialogs_ms.
5. Patch 1 (cache de resolucao em dxUIShader) junto/se confirmado pela auditoria do passo 2.
6. Video/sky (preview Load ruido, faixa preta sky): hipotese SECUNDARIA e SEPARADA (shader/textura mutavel de verdade), NAO misturar com texto. Atacar so depois que texto estiver 100% em B3+cache.

### Piso de seguranca
- B3 = visual completo, dialogs_ms ~22 ms (commit 304d95777). Rollback garantido por backup .bak_* + hash. O pivot VOLTA ao B3 como base; cache e aditivo sobre B3, nao substitui o piso.
- B5.4 = preserve shader (commit 2d8a2591a; registro ba0423036).
- B5.5 = merge on, ganho B5 revelado artefato (commit 4109206c0; registro bloco RESULTADO + este bloco TERCEIRO).
- B5.3 = merge off diagnostico (commit 5e7b5e980).
- B5.2 = falsificada/revertida (commit 3c87c565b registra reversao).

## [2026-12-21] Bloco AUDITORIA GetBaseTexture V2 — VEREDITO PATCH 1 vs PATCH 2 + ORDEM DE BALAS
CONTEXTO: auditoria read-only (Comando XR_GETBASE_AUDIT_V2_EOF) executada apos o bloco TERCEIRO. Objetivo: dimensionar Patch 1 (cache de resolucao em dxUIShader) vs Patch 2 (cache de geometria em CUIStaticItem) com evidencia de linha, nao com achismo do terceiro.

### Fatos de linha confirmados
- get_Width/get_Height (SH_Texture.h:97/103) retornam m_width/m_height (195/196). Getters triviais de member, nao virtuais, nao caros. O custo de GetBaseTextureResolution NAO esta nos getters.
- GetBaseTexture (dxUIShader.cpp:25-57) faz travessia pesada por frame: hShader->E[0]->passes[0] -> pass.T -> textures -> pass.constants->get(baseTexture) -> textures[index]. Isso roda em multiplos callers por frame (UIStaticItem::RenderInternal x2, Render, UIFrameWindow, UIFrameLineWnd, UIProgressShape, UITextureMaster). Patch 1 tem alvo REAL.
- dxUIShader::Copy (linha 6) faz *this = *(dxUIShader*)&_in. Se m_cachedRes/m_resCached forem adicionados, a atribuição copia o cache junto. Semanticamente correto: Copy replica shader existente, entao o cache do origem e o estado valido do destino. Invalidacao: create (linha 7) e destroy (linha 18). Copy NAO invalida — herda.
- Inputs de geometria do CUIStaticItem mapeados (secao 4): vPos, vSize, hShader, TextureRect, dwColor, eMirrorMode, angle, UI().m_currentPointType, escala global via ClientToScreenScaled/AlignPixel (secao 5). Precedente de invalidacao parcial ja existe: uFlags.flValidTextureRect (header linha 23, usado em RenderInternal linhas 44/128). Patch 2 tem lista de invalidacao clara.
- Nenhum cache existe ainda (existing_cache_matches=0). Patch 1 e 2 sao aditivos limpos, sem conflito.

### Veredito Patch 1 vs Patch 2
- Patch 1 (cache resolucao): alvo real (GetBaseTexture travessia), risco BAIXO (local em dxUIShader, invalidacao create/destroy, Copy herda). Ganho REAL mas NAO CRAVADO em ms sem medicao. Depende de quantos callers unicos de GetBaseTextureResolution rodam por frame.
- Patch 2 (cache geometria): ataca o coracao de seq_ms (ClientToScreenScaled + AlignPixel + UVs + montagem de vertice). Ganho DOMINANTE. Risco MEDIO (chave de cache + invalidacao em escala global). Precedente flValidTextureRect facilita.
- Correcao ao terceiro: ele colocou Patch 1 como "ganho imediato ~5-7ms". Auditoria confirma alvo real, mas NAO posso cravar 5-7ms sem medir. Patch 2 e o ganho principal, nao Patch 1. Prioridade do terceiro (Patch 1 primeiro) esta certa em RISCO (Patch 1 mais seguro), mas invertida em IMPACTO (Patch 2 maior).

### Decisao de ordem de balas
1. PIVOT para B3: desligar batch em dxUIRender.cpp (backup/gate). Base visual 100%, sem Falha 1 (shader perdido) nem Falha 2 (m_batchBaseOffset nao avanca). Texto volta a aparecer. Batch abandonado como frente de performance (empata com B3 quando correto).
2. BALA 1: Patch 1 (cache de resolucao em dxUIShader) sobre B3. Seguro, local, valida o metodo de cache. Build + medicao de seq_ms/dialogs_ms.
3. BALA 2: Patch 2 (cache de geometria em CUIStaticItem) sobre B3+Patch1. Ganho principal. Build + medicao.
4. VIDEO/SKY: hipotese SECUNDARIA e SEPARADA (shader/textura mutavel de verdade, movie/video em dxUIShader::create). NAO misturar com texto. Atacar so depois que texto estiver 100% em B3+cache.

### Ressalva honesta sobre o pivot
- O pivot desliga o batch, entao dialogs_ms volta a ~22ms (B3). Patch 1 e 2 devem trazer isso para baixo. Se nao trouxerem, o ganho real e menor que o ilusorio da B5 (que era artefato de pular draws). Mas o visual estara 100% correto, e o caminho e conhecido.
- Patch 2 e a aposta real. Se ele funcionar, ataca seq_ms direto e pode levar a 60fps com folga. Se nao, voltamos a B3 e aceitamos ~22ms como piso visual correto, e atacamos por outra via (atlas de UI, menos state changes, cache de clipping).

### Piso de seguranca
- B3 = visual completo, dialogs_ms ~22 ms (commit 304d95777). Rollback garantido por backup .bak_* + hash. O pivot VOLTA ao B3 como base.
- B5.4 = preserve shader (commit 2d8a2591a; registro ba0423036).
- B5.5 = merge on, ganho B5 revelado artefato (commit 4109206c0; registros bloco RESULTADO + TERCEIRO + este AUDITORIA_V2).
- B5.3 = merge off diagnostico (commit 5e7b5e980).
- B5.2 = falsificada/revertida (commit 3c87c565b registra reversao).

## [2026-12-21] Bloco PIVOT B3 ESCOPO — AUDITORIA DE ESCOPO + DECISAO: RESTAURAR 5 ARQUIVOS DO B3
FOCO (1 problema): definir com evidencia qual e o metodo seguro do pivot para B3 antes de alterar codigo.
BASE ATUAL NO MOMENTO DO REGISTRO: B5.5 commit 4109206c0, com registros documentais ate 81190c4ae. glBufferUtils.cpp permanece identico ao B3.

### Auditoria de escopo read-only
Arquivos em src/ alterados desde B3 (304d95777) ate HEAD:
- src/Include/xrRender/UIRender.h        +5    # virtual no-op da API de batch
- src/Layers/xrRender/dxUIRender.cpp   +216/-2 # implementacao do batch; unicas remocoes sao CacheSetXformWorld/CacheSetCullMode one-liner originais
- src/Layers/xrRender/dxUIRender.h      +34    # estado/membros do batch: StaticRange, staging TL/LIT, contadores, FlushCurrentBatch
- src/xrGame/MainMenu.cpp                +4    # chamadas BeginStaticBatch/EndStaticBatch em dois caminhos de render de dialogos
- src/xrUICore/Static/UIStaticItem.cpp  +27    # BeginStaticPrimitive + diagnostico XR_SKIP_UI_STATIC_RENDER

Total:
- 5 files changed, 286 insertions(+), 2 deletions(-)

### Fatos decisivos
- glBufferUtils.cpp esta identico ao B3. Nao faz parte do pivot.
- B3 nao tinha nenhum marcador de batch: XR_UI_STATIC_BATCH=0, BeginStaticBatch=0, EndStaticBatch=0, FlushCurrentBatch=0, StaticRange=0, m_batchBaseOffset=0, m_currentBatchShader=0, UI_BATCH=0.
- Todas as mudancas desde B3 nos 5 arquivos sao superficie do batch ou diagnostico associado ao batch.
- Nao foi encontrada mudanca nao-batch util escondida nesses 5 arquivos.
- Logs [UI_BATCH] sao especificos do batch e serao perdidos no pivot. Isso e aceito.
- Medidores gerais de menu (UI_MS, MENU_MS, SUBMS, GL_MENU_DIAG) nao estao em dxUIRender.cpp; a auditoria de marcadores mostrou isso.

### Metodo escolhido: RESTAURAR 5 ARQUIVOS DO B3
Em vez de apenas macro-off XR_UI_STATIC_BATCH=0, o pivot restaura exatamente estes arquivos do commit 304d95777:
- src/Include/xrRender/UIRender.h
- src/Layers/xrRender/dxUIRender.cpp
- src/Layers/xrRender/dxUIRender.h
- src/xrGame/MainMenu.cpp
- src/xrUICore/Static/UIStaticItem.cpp

### Por que nao macro-off
Macro-off deixaria:
- estado morto no header (StaticRange, staging arrays, contadores);
- API no-op na interface;
- chamadas Begin/EndStaticBatch em MainMenu;
- BeginStaticPrimitive em UIStaticItem;
- divergencia parcial do piso B3 comprovado.
Restaurar os 5 arquivos volta ao piso visual exato B3, sem sobra de batch.

### Proximo comando unico
Aplicar pivot B3 localmente, sem commit:
- backup de cada um dos 5 arquivos com sufixo .bak_pivot_b3;
- restaurar conteudo do blob B3 para cada arquivo;
- validar marcadores: batch=0, preserve=0, merge-off=0, Begin/EndStaticBatch=0, BeginStaticPrimitive=0, UI_BATCH=0;
- validar glBufferUtils.cpp intacto;
- nao commitar, nao pushear, nao buildar.

### Piso de seguranca
- B3 = visual completo, dialogs_ms ~22 ms (commit 304d95777). Rollback garantido por backup .bak_* + hash.
- B5.4 = preserve shader (commit 2d8a2591a; registro ba0423036).
- B5.5 = merge on, ganho B5 revelado artefato (commit 4109206c0; registros RESULTADO + TERCEIRO + AUDITORIA_V2 + este PIVOT_SCOPE).
- B5.3 = merge off diagnostico (commit 5e7b5e980).
- B5.2 = falsificada/revertida (commit 3c87c565b registra reversao).

## [2026-12-21] Bloco PIVOT B3 RESULTADO — BUILD MEDIDO E VALIDADO EM RUNTIME (baseline B3 confirmado; ruído do preview = frente separada)
FOCO (1 problema): fechar o ciclo do pivot B3 com numero honesto e visual confirmado, liberando Patch 1 sobre base limpa.

### Correcao de rastro (honestidade)
- A primeira tentativa deste registro (XR_PIVOT_B3_RESULT_EOF) ABORTOU com "FAIL: seq_ms faixa zero" / "sum_ms faixa zero". CAUSA: BUG MEU de booleano no gate (exit (s>0) em vez de exit !(s>0)), que fazia o gate falhar JUSTAMENTE quando o numero era bom. Os dados ja confirmavam B3 (seq_ms=26.85, sum_ms=28.69). Nada foi gravado na tentativa abortada (parou antes do backup). Este V2 corrige o booleano e aperta a faixa oficial de seq/sum para [15,40] para cortar 1 frame de loading (seq_ms=53.26/sum_ms=55.09) que contaminava a faixa [15,100].

### Build medido
- Commit do pivot: 0675821a4 (5 arquivos src byte-a-byte identicos ao B3 304d95777; glBufferUtils.cpp intacto; MASTER_PLAN.md com bloco PIVOT B3 ESCOPO).
- Visual confirmado por 3 prints (main / Load / Options):
  - TEXTO 100% restaurado (New game/Load game/Multiplayer/Options/Credits/Exit to Windows; labels do Options; lista de saves; botoes Load/Delete/Cancel). Confirma Falha 2 (m_batchBaseOffset) era artefato do batch.
  - BUGS MAIORES = 0 (sem painel atravessando, sem botao fantasma, sem invasao de imagem no Options). Confirma Falha 1 (shader perdido) era artefato do batch.
  - RUIDO DO PREVIEW DO LOAD PERSISTE no B3 puro. ACHADO: NAO e artefato do batch. E frente SEPARADA de textura/preview/screenshot/video. Registrada como pendencia propria, NAO atacada aqui.

### Baseline OFICIAL (metodo: dialogs/ui/total em [15,100]; seq/sum limpos em [15,40] cortando loading)
- dialogs_ms [15,100] : 25.32 n=47 min=19.66 max=28.38
- ui_ms      [15,100] : 25.51 n=47 min=19.88 max=28.58
- total_ms   [15,100] : 26.08 n=47 min=20.52 max=29.21
- seq_ms     [15,40]  : 26.39 n=57 min=17.93 max=33.06   (OFICIAL limpo)
- sum_ms     [15,40]  : 28.23 n=57 min=19.44 max=34.64   (OFICIAL limpo)
- Referencia (faixa ampla, inclui 1 loading):
  - seq_ms [15,100] : 26.85 n=58 min=17.93 max=53.26
  - sum_ms [15,100] : 28.69 n=58 min=19.44 max=55.09
- Confirmacao por ultimas 5 linhas brutas (final estavel):
  - dialogs_ms tail5 : 23.36 n=5
  - ui_ms      tail5 : 23.54 n=5
  - total_ms   tail5 : 24.07 n=5
  - seq_ms     tail5 : 24.40 n=5
  - sum_ms     tail5 : 26.20 n=5

### Correcao de metodo (por que numeros anteriores eram artefato)
- stable10=12.70: tail -10 pegou 4 zeros de idle + transicao + estaveis. Diluicao para BAIXO. NAO e baseline.
- threshold >=15 sem teto (46.47): capturou spike de boot dialogs_ms=1040.77. Inflacao para CIMA. NAO e baseline.
- seq/sum em [15,100] (26.85/28.69): ainda incluia 1 loading (53.26/55.09). Por isso o oficial usa [15,40].
- Metodo correto = faixa com teto por medidor: dialogs/ui/total nunca tem loading (max 28-29); seq/sum tem, entao teto 40. Resultado ~23-26 ms, coerente com piso B3 historico (~22 ms) dentro de variacao device/thermal.

### GL
- glErr_after: apenas 0x0 (0 ocorrencias nao-zero).
- status: 0x8CD5 (GL_FRAMEBUFFER_COMPLETE) presente (8470 ocorrencias).
- FBO_after=1 consistente nos u_setrt do menu.

### Decisao
- Pivot B3 VALIDADO em runtime: visual 100% + baseline B3 confirmado.
- PATCH 1 LIBERADO para aplicacao sobre esta base (cache de resolucao em dxUIShader; dxUIShader.* ja confirmado identico ao B3 no prep read-only).
- PATCH 2 (cache de geometria em CUIStaticItem) vem depois, atacando seq_ms ~24-26 ms (o ladrao real de CPU).
- RUIDO DO PREVIEW: bala separada, depois de Patch 1/2, como problema unico proprio (textura/preview/screenshot/video; candidatos localizados: UIStaticItem vtx_video_size, UITextureMaster/UIStatic caminho video, MainMenu flGameSaveScreenshot/Screenshot, UILoadingScreen).

### Piso de seguranca
- B3 = visual completo, dialogs_ms ~22-26 ms (commit 304d95777; pivot 0675821a4 restaura exatamente estes 5 arquivos). Rollback por hash + backups .bak_pivot_b3.
- B5.5 = merge on, ganho B5 revelado artefato (commit 4109206c0; registros RESULTADO + TERCEIRO + AUDITORIA_V2 + PIVOT_SCOPE + este RESULTADO).
- B5.4 = preserve shader (commit 2d8a2591a; registro ba0423036).
- B5.3 = merge off diagnostico (commit 5e7b5e980).
- B5.2 = falsificada/revertida (commit 3c87c565b registra reversao).

## [2026-12-21] Bloco PATCH 1 APLICADO — cache de resolucao em dxUIShader, insertion-only, sem cache negativo, sobre B3 confirmado em runtime
FOCO (1 problema): aplicar Patch 1 (cache de resolucao em dxUIShader) sobre a base B3 validada em runtime, com evidencia de linha e gate deterministico.

### Evidencia da aplicacao (XR_PATCH1_APPLY_V3_EOF, gate PASS)
- Arquivos modificados: src/Layers/xrRender/dxUIShader.h (+2 linhas), src/Layers/xrRender/dxUIShader.cpp (+11/-1 linhas).
- Diffstat: h_added=2 h_removed=0 c_added=11 c_removed=1. Total: 13 insertions(+), 1 deletion(-).
- Metodo: awk insertion-only. Preserva byte-a-byte o corpo original de GetBaseTextureResolution (GetBaseTexture, !texture, res={}, return false) e so INSERE a camada de cache. NAO substitui a funcao inteira.
- .h: +2 membros mutable apos baseTexture: mutable Fvector2 m_cachedBaseRes{}; mutable bool m_baseResCached = false;
- .cpp create(): +2 linhas de reset de cache apos hShader.create(sh, tex).
- .cpp destroy(): one-liner expandida para incluir reset de cache.
- .cpp GetBaseTextureResolution(): +6 linhas de cache-hit (if m_baseResCached -> res=m_cachedBaseRes -> return true) + 2 linhas de cache-write (m_cachedBaseRes=res; m_baseResCached=true) apos sucesso. Branch !texture retorna false SEM escrever cache (zero cache negativo).
- Ordem validada no arquivo real: ln_if_cached=3 < ln_read_cache=5 < ln_get_base_texture=9 < ln_if_not_texture=10 < ln_return_false=13 < ln_success_res=16 < ln_cache_write=17 < ln_flag_true=18. func_lines=20. neg_cache=0. neg_flag=0.
- Copy(): *this = *(dxUIShader*)&_in. Herda o cache junto. Semanticamente correto: Copy replica shader existente, entao o cache do origem e o estado valido do destino. NAO invalida.
- GetBaseTexture(): const. NAO toca o cache. GetBaseTextureResolution(): nao-const. Escreve o cache. Consistente.
- GetImGuiTextureId(): NAO tocado neste Patch 1. Caminho ImGui/debug, envolve ponteiro/ID de textura. NAO misturado.
- DBG-VTX: preservado (2 ocorrencias). NAO removido.
- operator==: so compara hShader. NAO compara cache. Consistente.
- batch_markers=0 nos 2 arquivos modificados e nos 5 arquivos do pivot.
- 5 arquivos do pivot ainda IDENTICO_B3 (304d95777). glBufferUtils.cpp intacto vs HEAD e vs B3. gl_todo=1.
- HEAD b45bb0f2b SEM commit. tracked_modified=2. patch1_backups=2.
- Backups: .bak_patch1_dxuishader (2 arquivos, criados apos validacao do tmp e diffstat). Evidencia .bak_patch1_dxuishader.failed_tmp_validation (2 arquivos, mantidos como rastro da tentativa V2 abortada por bug de contador meu).

### Correcao de rastro (honestidade)
- V1 abortou por bug de validador: rg sem -F para padroes com {} e (), e awk com sintaxe errada (} extra). Nenhum arquivo real alterado.
- V2 abortou por bug de contador meu: expectativa c_added=23/c_removed=13 (desenhada para substituicao de funcao inteira, mas o awk e insertion-only) + grep '^\+[^+]' que descartava a linha em branco inserida. Nenhum arquivo real alterado (abort antes da secao 7).
- V3 corrigiu: contador awk '/^\+/ && !/^\+\+/' (inclui '+' nu) + expectativa c_added=11/c_removed=1. PASS.
- O patch em si estava correto desde o V1. Os aborts foram do validador/contador, nao do codigo.

### Decisao
- PATCH 1 APLICADO LOCALMENTE sobre B3 confirmado em runtime.
- Proximo passo: commit+push do Patch 1 (dxUIShader.h/.cpp + este registro). Dispara Actions.
- Depois: Actions verde -> instala -> 3 prints (confirmar visual nao regrediu) -> GATE de medição (faixa [15,100]/[15,40]) -> compara dialogs_ms/ui_ms/seq_ms/sum_ms contra baseline B3 (25.32/25.51/26.39/28.23 faixa; 23.36/23.54/24.40/26.20 tail5) -> registro PATCH 1 RESULTADO com delta real ou "sem ganho mensuravel".
- NAO cravo ganho sem medir. Mesma regua do terceiro.
- Patch 2 (cache de geometria em CUIStaticItem) vem depois, atacando seq_ms ~24-26 ms (o ladrao real de CPU).
- Ruido do preview: bala separada, depois de Patch 1/2.

### Piso de seguranca
- B3 = visual completo, dialogs_ms ~22-26 ms (commit 304d95777; pivot 0675821a4 restaura exatamente estes 5 arquivos). Rollback por hash + backups .bak_pivot_b3.
- Pivot B3 = 0675821a4. RESULTADO do pivot = b45bb0f2b.
- Patch 1 = aplicacao local sobre b45bb0f2b. Rollback por .bak_patch1_dxuishader (cp f.bak_patch1_dxuishader f).
- B5.5 = merge on, ganho B5 revelado artefato (commit 4109206c0).
- B5.4 = preserve shader (commit 2d8a2591a; registro ba0423036).
- B5.3 = merge off diagnostico (commit 5e7b5e980).
- B5.2 = falsificada/revertida (commit 3c87c565b registra reversao).

## [2026-12-22] Bloco PATCH 1 ROLLBACK POR REGRESSAO VISUAL — ganho medido existe, mas visual inaceitavel; cache de resolucao em dxUIShader e inseguro para UI dinamica/movie/streamed
FOCO (1 problema): reverter Patch 1 para o piso B3/pivot RESULTADO, preservar evidencia da regressao e impedir progresso com menu quebrado.

### Evidencia visual (prints 15:10/15:11)
- Main menu: fundo virou faixas cinzas horizontais; painel/itens parcialmente visiveis; animacao de hover virou quadrado preto; passada de mouse buga opcoes.
- Load game: ao entrar em loading, algumas animacoes voltam temporariamente; ao voltar ao menu, o bug retorna.
- Options: painel/configuracoes tambem com artefato/fundo quebrado.
- Usuario observou pequeno ganho de FPS, mas visual regrediu severamente.

### Medicao do Patch 1 (gate tecnico PASS, gate visual FAIL)
- Build medido: commit 8f67e9b3d.
- Assinatura: UI_BATCH=0, SKIP=0, glErr=0x0, status=0x8CD5.
- Patch1 range:
  - dialogs_ms [15,100] : 22.34 n=76 min=18.55 max=27.43
  - ui_ms      [15,100] : 22.52 n=76 min=18.73 max=27.60
  - total_ms   [15,100] : 23.08 n=76 min=19.25 max=28.17
  - seq_ms     [15,40]  : 23.52 n=91 min=19.36 max=32.96
  - sum_ms     [15,40]  : 25.29 n=91 min=21.16 max=34.68
- Patch1 tail5:
  - dialogs_ms tail5 : 22.23 n=5
  - ui_ms      tail5 : 22.41 n=5
  - total_ms   tail5 : 23.07 n=5
  - seq_ms     tail5 : 23.22 n=5
  - sum_ms     tail5 : 24.92 n=5
- Delta vs B3 range:
  - dialogs -2.98
  - ui      -2.99
  - total   -3.00
  - seq     -2.87
  - sum     -2.94
- Delta vs B3 tail5:
  - dialogs -1.13
  - ui      -1.13
  - total   -1.00
  - seq     -1.18
  - sum     -1.28
- Leitura fria: o cache reduziu CPU, mas corrompeu render UI. Ganho nao e aceitavel com menu quebrado.

### Causa raiz hipotetica (forte, a confirmar com diagnostico read-only)
- O cache foi colocado por objeto dxUIShader, com invalidacao apenas em create()/destroy().
- GetBaseTextureResolution() original consulta a textura atual a cada chamada; o cache congela width/height da primeira consulta bem-sucedida.
- UI shaders podem envolver texturas dinamicas/movie/video/streamed/lazy-loaded ou ser copiados/reutilizados sem passar por create()/destroy().
- Se a textura muda de tamanho/disponibilidade depois da primeira consulta, o cache fica stale.
- Callers usam resolucao para UV/vertex:
  - src/xrUICore/Static/UIStaticItem.cpp
  - src/xrUICore/Windows/UIFrameWindow.cpp
  - src/xrUICore/Windows/UIFrameLineWnd.cpp
  - src/xrUICore/ProgressBar/UIProgressShape.cpp
  - src/xrUICore/XML/UITextureMaster.cpp
- Sintomas (faixas, quadrado preto, animacao quebrada, restauracao parcial ao entrar em loading) sao consistentes com dimensao/UV stale, nao com batch.
- Copy()/atribuicao implicita propagam m_cachedBaseRes/m_baseResCached; isso pode espalhar estado stale entre shaders.

### Decisao
- PATCH 1 REVERTIDO. dxUIShader.h/.cpp restaurados para estado identico ao B3/pivot RESULTADO (b45bb0f2b).
- Nenhum outro arquivo alterado.
- 5 arquivos do pivot permanecem B3.
- glBufferUtils.cpp permanece intacto.
- Pequeno ganho de FPS nao compra menu quebrado. Visual 100% e gate obrigatorio.
- Nao aplicar Patch 2 sobre base com Patch 1 quebrado.
- Futuro Patch 1 somente apos redesenho seguro e diagnostico:
  - cache com invalidacao por versao/generacao da textura; ou
  - cache em nivel de UI item com ciclo de vida explicito; ou
  - restricao comprovada a texturas estaticas; ou
  - remocao definitiva do cache em dxUIShader se o custo nao justificar risco.

### Proximo passo unico apos este rollback versionado
1. Actions do revert verde.
2. Instala APK do revert.
3. Confirma visual B3 100% (main/Load/Options, hover/animacoes sem artefato).
4. So entao diagnostico read-only da lifecycle dxUIShader/CTexture e callers de GetBaseTextureResolution para confirmar stale cache antes de qualquer Patch 1 v2.

### Piso de seguranca
- B3 = 304d95777.
- Pivot B3 = 0675821a4.
- Pivot RESULTADO = b45bb0f2b.
- Patch 1 quebrado = 8f67e9b3d.
- Rollback = novo commit sobre 8f67e9b3d, restaurando apenas dxUIShader.* para b45bb0f2b/B3 e registrando esta evidencia.
- Backups:
  - .bak_patch1_dxuishader (estado Patch 1 local antes do commit original)
  - .bak_patch1_visual_regression (evidencia do Patch 1 commitado antes do rollback)
  - .bak_mp_before_patch1_rollback (master plan antes deste registro)

## [2026-12-22] Bloco PATCH 2 DIAG APLICADO CORRIGIDO — observador de resolucao de textura em CUIStaticItem; falso positivo anterior preservado; cache em dxUIShader descartado
FOCO (1 problema): versionar apenas o observador de CUIStaticItem para medir em runtime se a resolucao de textura muda/se perde sem hook do item, antes de qualquer cache real.

### Contexto decisivo
- Patch 1 em dxUIShader foi tentado, mediu ganho de CPU, mas quebrou visual do menu e foi revertido em 47fc07f32.
- Diagnostico read-only provou que cache de resolucao por objeto dxUIShader e inseguro por design:
  - GetBaseTexture() resolve textura atual via shader compartilhado hShader/pass.T/pass.constants/samp.index;
  - troca/stream/reload do slot nao notifica dxUIShader::create/destroy;
  - Copy() copia objeto inteiro;
  - FactoryPtr::operator= chama Copy();
  - CUIStaticItem::SetShader() atribui hShader sem resetar flags de tamanho/rect;
  - sem signal cheap de version/generation/dirty mapeado em shader/pass.
- DECISAO: Patch 1 v2 em dxUIShader DESCARTADO. Proxima frente legitima e cache/observacao em CUIStaticItem, que tem fronteira natural de ciclo de vida.

### Falso positivo anterior (preservado como evidencia)
- Primeira aplicacao do Patch 2 DIAG passou em contagem de strings, mas o awk casou o primeiro }; do arquivo e injetou membros dentro do enum EUIMirroring.
- Isso nao compilaria. Nenhum commit foi feito.
- Evidencias mantidas:
  - .bak_patch2_diag_b3_prebroken = B3 antes da tentativa quebrada;
  - .bak_patch2_diag_broken_enum_insert = estado quebrado com insercao no enum;
  - .bak_patch2_diag_ui_static_item = B3 antes da aplicacao corrigida.

### Correcao aplicada
- Nova ancoragem estrutural no .h: inserir diagnostico DEPOIS de void RenderInternal(float angle); e antes do fechamento final da classe.
- Ordem validada nos arquivos reais:
  - .h: enum_close < class_start < SetShader < RenderInternal(angle) < ResetTextureResolutionDiagnostic() < DiagnoseTextureResolution(...) < m_diagPrevTs < m_diagPrevValid < m_diagLogged < final_close.
  - .cpp: ResetTextureResolutionDiagnostic() < DiagnoseTextureResolution(...) < RenderInternal(pos) < RenderInternal(angle) < CreateShader < ResetTextureResolutionDiagnostic(); call.
- Diffstat:
  - UIStaticItem.h +6/-1
  - UIStaticItem.cpp +47/-2
- Observador:
  - captura bool ts_ok = hShader->GetBaseTextureResolution(ts);
  - chama DiagnoseTextureResolution(ts_ok, ts, "RenderInternal-pos" ou "RenderInternal-angle");
  - loga [DBG-ITEMTS] change quando resolucao valida muda;
  - loga [DBG-ITEMTS] lost quando resolucao valida passa a falhar;
  - reseta estado diagnostico em construtor, SetShader e CreateShader;
  - NAO altera UV, vertex, size, texture rect, shader, render state, GL, batch.

### Estado local validado antes do commit
- HEAD antes: 47fc07f32.
- Arquivos modificados: somente src/xrUICore/Static/UIStaticItem.h e src/xrUICore/Static/UIStaticItem.cpp.
- dxUIShader.*, UIRender.h, dxUIRender.cpp/h, MainMenu.cpp ainda IDENTICO_B3.
- glBufferUtils.cpp intacto vs HEAD e vs B3; gl_todo=1.
- batch_markers=0 em todos os arquivos vigiados.
- Backups/evidencias:
  - new_patch2_diag_backups=2
  - prebroken_b3_evidence=2
  - broken_enum_evidence=2

### Decisao
- COMMITAR APENAS O OBSERVADOR CORRIGIDO + ESTE REGISTRO.
- Proximo passo apos Actions verde:
  1. instalar APK do commit do observador;
  2. gate visual obrigatorio: main menu, hover/animacao, Load game, Options devem permanecer identicos ao B3;
  3. coletar log com rg -n '\[DBG-ITEMTS\]' /sdcard/XRay/logs/engine_early.log;
  4. interpretar friamente:
     - se aparecer change inesperado, nao cacheamos ainda;
     - se aparecer lost, ha destroy/null sem hook do item;
     - se nao aparecer nada inesperado e visual permanecer B3, cache real em CUIStaticItem vira proximo cartucho legitimo.
- NAO aplicar cache real antes deste gate empirico.
- NAO cravo ganho sem medir. NAO cravo seguranca sem log.

### Piso de seguranca
- B3 = 304d95777.
- Pivot B3 = 0675821a4.
- Pivot RESULTADO = b45bb0f2b.
- Patch 1 quebrado = 8f67e9b3d.
- Rollback Patch 1 = 47fc07f32.
- Patch 2 DIAG corrigido = novo commit sobre 47fc07f32, alterando somente UIStaticItem.h/.cpp + MASTER_PLAN.md.
- Rollback local do observador: cp src/xrUICore/Static/UIStaticItem.h.bak_patch2_diag_ui_static_item src/xrUICore/Static/UIStaticItem.h; cp src/xrUICore/Static/UIStaticItem.cpp.bak_patch2_diag_ui_static_item src/xrUICore/Static/UIStaticItem.cpp.

## [2026-12-22] Bloco PATCH 2 DIAG RESULTADO — observador de resolucao em CUIStaticItem passou o gate duplo; resolucao estavel por item no caminho testado; observador aposentado
FOCO (1 problema): registrar o resultado empirico do observador antes de aposenta-lo em favor do cache real.

### Gate duplo do observador (build 1fc452e9b)
- Visual PASS (prints 17:26/17:27): main menu sem faixas; hover/animacao sem quadrado preto; Load game sem artefato; Options sem artefato. Identico ao B3.
- Tecnico PASS: rg -n '\[DBG-ITEMTS\]' /sdcard/XRay/logs/engine_early.log retornou VAZIO.
- Leitura fria: o observador roda em todo frame, todo item (RenderInternal pos e angle). Zero [DBG-ITEMTS] = nenhuma mudanca de resolucao valida (change) e nenhuma perda silenciosa (lost) no caminho testado.
- Conclusao medida: a resolucao de textura e ESTAVEL na granularidade de CUIStaticItem no caminho menu/Load/Options. Isso converte a hipotese que matou o Patch 1 em fato.

### Por que isso destrava cache no item e nao no shader
- Patch 1 cachou em dxUIShader, cuja resolucao depende do shader COMPARTILHADO (hShader/pass.T/pass.constants/samp.index) e e propagada por Copy()/FactoryPtr::operator=/SetShader sem reset. Inseguro por design (confirmado no read-only V3).
- CUIStaticItem tem fronteira propria de ciclo de vida (CreateShader/SetShader/Init + flags flValidSize/flValidTextureRect). O observador provou estabilidade dentro dessa fronteira. Logo o cache seguro vive no item.

### Risco residual honesto (nao cravo seguranca absoluta)
- O auditor cobriu apenas o caminho testado (menu/Load/Options), nao o jogo inteiro.
- A sentinela inited() cobre destroy externo sem hook (GetShader()->destroy() existe no UILoadingScreen), mas NAO cobre troca do slot textures[index].second sem destroy (streaming reatribuindo textura dentro do shader vivo).
- Detector de mismatch para caminhos nao cobertos = gate visual no build do cache: se o cache ficar stale em algum cenario, o visual quebra (igual Patch 1) e o rollback e imediato.
- Decisao: aposentar o observador (auditoria ja cumprida) e substituir por cache + sentinela + contadores [DBG-ITEMCACHE]. Manter auditoria frame-a-frame E cache e mutuamente exclusivo no hot path.

### Piso
- Observador commitado e no remoto: 1fc452e9b (origin/limpeza/blocos).
- Rollback do observador nao necessario: ele passa o gate; e aposentado em favor do cache, nao revertido por falha.

## [2026-12-22] Bloco PATCH 2 CACHE APLICADO — cache de resolucao por CUIStaticItem; invalidacao nos hooks + sentinela barata inited() + contadores [DBG-ITEMCACHE]; sem alterar UV/vertex/render; gate visual obrigatorio no build
FOCO (1 problema): versionar o cache real do item, com as 3 camadas de seguranca e o risco residual escrito, para buildar e medir contra baseline B3.

### Desenho do cache (revisado linha-a-linha, nao superficial)
- Membros no item: Fvector2 m_cachedTs{}; bool m_cacheValid = false;
- Helper GetCachedTextureResolution(ts):
  - HIT: se m_cacheValid && hShader && hShader->inited() -> devolve m_cachedTs, ++hit, return true (sem traversao).
  - SENTINELA: se m_cacheValid mas shader nao inited (destroy externo sem hook) -> invalida (++inv), cai na traversao.
  - MISS: refaz hShader && hShader->GetBaseTextureResolution(ts); se ok popula cache (m_cachedTs.set(ts); m_cacheValid=true); ++miss; return ok.
  - SEM cache negativo: falha de GetBaseTextureResolution nao e memorizada; retorna false e o caller original comporta como no B3.
- Invalidacao nos hooks: InvalidateTextureResolutionCache() chamado em CreateShader (pos-set das flags FALSE) e em SetShader (inline no header). Init() chama CreateShader, logo cobre Init.
- Sentinela barata hShader->inited(): testa o ref_shader interno (bool, sem traversao), pega o buraco do GetShader()->destroy() do UILoadingScreen. hShader && antes do ->inited() evita deref em factory-ptr vazio.
- Contadores de prova-de-vida/saude: [DBG-ITEMCACHE] online (primeira chamada) e [DBG-ITEMCACHE] summary calls/hit/miss/inv a cada 2048 chamadas. Permitem distinguir "rodou e estavel" de "APK errado" e detectar invalidacao descontrolada.
- NAO altera: UV, vertex, size, texture rect, shader, render state, GL, batch. Invariantes preservados (SetSize(ts) x2, TextureRect.*/ts.* x2, hp{0.5f/ts.x,..}, PushPoint x6, StartPrimitive 8/32, FlushPrimitive x2).

### Diffstat vs B3-pristino
- UIStaticItem.h +5/-1
- UIStaticItem.cpp +47/-3
- (vs observador 1fc452e9b: h +5/-6, c +37/-38 — substituicao limpa do observador por cache, sem resíduo.)

### Estado local validado antes do commit
- HEAD antes: 1fc452e9b (observador, no remoto).
- Arquivos modificados: somente UIStaticItem.h/.cpp.
- dxUIShader.*, UIRender.h, dxUIRender.cpp/h, MainMenu.cpp ainda IDENTICO_B3.
- glBufferUtils.cpp intacto vs HEAD e vs B3; gl_todo=1.
- batch_markers=0 em todos os vigiados.
- Ordem estrutural confirmada nos reais: .h enum<class<setshader<render_angle<inv<getcached<mts<mvalid<final (cache na private, nao no enum); .cpp inv_def<getcached_def<render_pos<render_angle<create_shader<inv_call.
- Observador ausente nos reais (OBSERVER_MARKERS=0; probe vtx=0).
- Backups: b3_pristino=2 (.bak_patch2_diag_ui_static_item), cache_pre_observer=2 (.bak_patch2_cache_pre_observer).

### Decisao e proximo passo
- COMMITAR APENAS cache + este registro (3 arquivos rastreados).
- Proximo passo apos Actions verde:
  1. instalar APK do commit do cache;
  2. gate visual OBRIGATORIO: main/Load/Options + hover/animacao devem permanecer identicos ao B3. Se quebrar = stale nao coberto -> rollback imediato (cp .bak_patch2_cache_pre_observer) + registro da causa;
  3. ler rg -n '\[DBG-ITEMCACHE\]' /sdcard/XRay/logs/engine_early.log: esperado online presente e summary com hit crescendo; se online ausente = APK errado; se inv crescer sem motivo = hook de invalidacao insuficiente, investigar antes de cravar ganho;
  4. medir contra baseline B3 (range dialogs 25.32 / ui 25.51 / total 26.08 / seq 26.39 / sum 28.23; tail5 23.36 / 23.54 / 24.07 / 24.40 / 26.20), mesmo metodo [15,100]/[15,40];
  5. registrar PATCH 2 CACHE RESULTADO com delta real ou "sem ganho mensuravel". NAO cravo ganho sem medir. NAO cravo seguranca absoluta sem gate visual.

### Piso de seguranca
- B3 = 304d95777.
- Pivot B3 = 0675821a4.
- Pivot RESULTADO = b45bb0f2b.
- Patch 1 quebrado = 8f67e9b3d.
- Rollback Patch 1 = 47fc07f32.
- Observador = 1fc452e9b (no remoto; gate PASS; aposentado em favor do cache).
- Patch 2 CACHE = novo commit sobre 1fc452e9b, alterando somente UIStaticItem.h/.cpp + MASTER_PLAN.md.
- Rollback local do cache: cp src/xrUICore/Static/UIStaticItem.h.bak_patch2_cache_pre_observer src/xrUICore/Static/UIStaticItem.h; cp src/xrUICore/Static/UIStaticItem.cpp.bak_patch2_cache_pre_observer src/xrUICore/Static/UIStaticItem.cpp.

## [2026-12-22] Bloco PATCH 2 CACHE RESULTADO FAIL + OPENCODE VEREDITO FINAL — causa H2 confirmada via disco; Opcao B VIABEL; H1/H4 refutadas; rollback versionado
FOCO (1 problema): fechar a seguranca do remoto (rollback do cache quebrado) e registrar o veredito frio do Opencode que varreu o disco vivo, antes de qualquer nova frente de otimizacao.

### Fonte e metodo do diagnostico (correcao de processo)
- Auditoria anterior ficou presa em bolha de `git show` de 2 commits e nao varreu call sites; por isso H1/H4 morreram em inconclusiva. Culpa minha: impus "leia sempre git show, nunca disco" para proteger a forense do UIStaticItem quebrado, mas a regra vazou para todo o repo.
- Auditoria final (esta): regra dividida. UIStaticItem.h/.cpp quebrado lido via `git show 931e40a70:` (nao existe mais no disco, rollback local). TODO o resto varrido no DISCO VIVO com rg. Sincronizacao confirmada (HEAD=remote=931e40a70 no momento da leitura do cache; working tree ja em B3).

### Runtime do cache (build 931e40a70)
- [DBG-ITEMCACHE] online presente; summary calls=22528 hit=22515 miss=12 inv=0; sem crash. Visual: menu quebrado (faixas/quadrado preto). Hit alto + inv=0 + visual quebrado = cache funcionando como projetado mas suprimindo side effect obrigatorio.

### Veredito por hipotese (evidencia arquivo:linha DO DISCO, exceto cache quebrado via git show)
- MESTRE (probe envenena cache): ordem CONFIRMADA (UIStaticItem.cpp:248 Render() chama GetCachedTextureResolution(vtx_ts) antes de RenderInternal :261). VALOR REFUTADO: probe guardava o MESMO resultado de fetch fresco. ERRO MEU DE INFERENCIA registrado: confundi ordem suspeita com valor errado; o probe era sintoma, nao doenca.
- H2 side effect: CONFIRMADA = CAUSA RAIZ. GetBaseTextureResolution (dxUIShader.cpp:75) -> texture->get_Width/get_Height (:84) -> desc_enshure (SH_Texture.h:99/105) -> desc_update quando !desc_valid (:146-149). desc_update (SH_Texture.cpp:334-344) muta o MESMO objeto CTexture (desc_cache=pSurface, m_width/m_height in-place); apply_seq (:141/146) e Load (:164) reatribuem pSurface/desc_cache do mesmo objeto, sem realocar CTexture. Com hit, GetBaseTextureResolution nao roda todo frame -> desc_update PULADO -> superficies video/theora/sequencia desatualizadas -> menu quebrado.
- H1 copy/move: REFUTADA. Nenhum call site de copia POR VALOR de CUIStaticItem entre itens renderizados. Membros por valor embutidos (UIStatic.h:112) sao composicao, nao copia de estado. Lacuna menor anotada: varri call sites de CUIStaticItem, nao de CUIStatic; mas irrelevante para a Opcao B (ver abaixo).
- H4 slot/stream: REFUTADA. Nenhuma reatribuicao de textures[index].second fora de create(). NUANCE: o Opencode misturou terminologia (dxUIShader::create da camada render vs CUIStaticItem::CreateShader da camada UI sao classes distintas), mas a conclusao de estabilidade do slot esta sustentada pela varredura de disco e e a que importa.

### Por que a Opcao B e inerentemente robusta (insight que reduz risco residual)
- Opcao B = cachear SO o CTexture* resolvido (pula traversao cara constants->get/_get/samp.index/textures[].second._get()), mas SEMPRE chamar get_Width/get_Height no ponteiro cacheado.
- Side effect desc_update preservado 100% (get_Width roda todo frame). Ponteiro estavel (H4 refutada: slot nao muda fora de create; create invalida).
- Mesmo se houvesse copia por valor propagando o ponteiro cacheado (H1), o pior caso ainda produz ponteiro CORRETO (slot estavel) E o side effect nunca e pulado. Logo a Opcao B NAO depende de invalidacao perfeita, ao contrario do cache de resolucao puro que quebrava.

### Correcao ao "conserto minimo" sugerido pela auditoria
- "Nao popular cache via probe / forcar miss antes de RenderInternal" e INSUFICIENTE: mesmo sem o probe tocar o cache, o proprio RenderInternal da hit e pula desc_update. A doenca e H2 em qualquer hit.
- Unicas vias honestas: (1) SEM CACHE = B3 (sem ganho, seguro, estado atual do working tree); (2) OPCAO B (ganho conservador: so a traversao de resolucao, side effect intacto). NAO ha via de cache de RESOLUCAO (valor) segura para textura dinamica.

### Decisao
- Cache de RESOLUCAO em CUIStaticItem MORTO para textura dinamica (H2). ROLLBACK versionado neste commit (UIStaticItem = B3 puro).
- Proximo problema UNICO (proximo bloco): codar a OPCAO B (cache de PONTEIRO CTexture*, sempre get_Width/get_Height), com invalidacao em CreateShader/SetShader/Init, gate visual OBRIGATORIO no build, e mediacao de ganho vs baseline B3. NAO misturar com este rollback. NAO cravo ganho sem medir; NAO cravo seguranca sem gate visual.

### Piso de seguranca
- B3 = 304d95777. Observador = 1fc452e9b (gate PASS; aposentado). Cache FALHO = 931e40a70 (fica na historia para forense; branch tip agora = rollback deste commit).
- Rollback = novo commit sobre 931e40a70, alterando somente UIStaticItem.h/.cpp (para B3) + MASTER_PLAN.md (este bloco).
- Evidencias no disco (untracked): .bak_patch2_diag_ui_static_item (B3-pristino), .bak_patch2_cache_failed_visual (cache que quebrou), .bak_patch2_cache_pre_observer, .bak_patch2_diag_b3_prebroken, .bak_patch2_diag_broken_enum_insert, diag_patch2_cache_fail_compact.txt, patch2_cache_mismatch_probe.diff (nao aplicado), relatorios deste rollback.

## [2026-12-22] Bloco OPCAO B FECHADA — cache de ponteiro CTexture* em dxUIShader descartado por risco/reward desproporcional; evidencia de scan em option_b_dxu_copy_resptr_check.txt
FOCO (1 problema): fechar a frente de cache de resolucao/ponteiro em UI com evidencia fria, antes de pivotar para frente de maior impacto.

### Evidencia do scan (option_b_dxu_copy_resptr_check.txt, 689 linhas)
- Buraco fatal: dxWallMarkArray.cpp:28 reatribui hShader diretamente sem create/destroy:
    ((dxUIShader*)&*res)->hShader = m_CollideMarks[...];
  Cache de CTexture* derivado de hShader ficaria stale nesse caminho. Invalidacao "so create/destroy" nao cobre.
- Copy() faz member-wise assignment (dxUIShader.cpp:6):
    void dxUIShader::Copy(IUIShader& _in) { *this = *((dxUIShader*)&_in); }
  Propagaria cache member se adicionado; combina com Buraco 1 para espalhar stale.
- Blender_Recorder_R2.cpp:225 e Blender_Recorder.cpp:197 modificam dest.T fora de create/destroy (provavelmente offline, mas aumenta superficie).
- R_constant_table::get() e const lookup (SH_Texture.h:204-205); merge() cria constantes mas e setup-time. Pular constants->get() na traversao cacheada NAO perde side effect obrigatorio.
- ref_texture = resptr_core<CTexture, resptrcode_texture> (SH_Texture.h:230); _get() retorna ponteiro cru valido enquanto handle vive; handle e resetado via hShader=... no Buraco 1.

### Calculo de custo-beneficio (nao cravado como medido; estimativa por analise de codigo)
- Traversao GetBaseTextureResolution(): 3-4 dereferences + 1 hash lookup (fast search shared_str) + 1 resptr _get() + 2 get_Width/get_Height (desc_enshure -> check desc_valid -> return campo).
- Estimativa: 1-5 microseconds por chamada em ARM mobile.
- ~100 elementos UI/frame => 0.1-0.5ms total.
- Frame budget baseline B3: dialogs=25.32ms, ui=25.51ms, total=26.08ms.
- Ganho maximo teorico: 0.4-2% do frame budget.
- Risco: ja matou Patch 1 (cache em dxUIShader, stale por Copy/shared state) e Patch 2 CACHE (cache de resolucao em CUIStaticItem, stale por desc_update pulado). Terceira tentativa na mesma area com ganho <2% e risco de visual = desproporcional.

### Decisao
- OPCAO B (cache de ponteiro CTexture* em dxUIShader) FECHADA. Nao implementar.
- Cache de RESOLUCAO (valor) em CUIStaticItem ja MORTO (H2: desc_update pulado).
- Cache de RESOLUCAO (valor) em dxUIShader ja MORTO (Patch 1: Copy/shared state stale).
- Fim da linha para otimizacao de traversao de resolucao de textura UI nesta base.

### Proxima frente (maior impacto, zero risco de visual)
- Pivot para as alavancas que atacam o frame budget real (25ms), nao a traversao (<0.5ms):
  1. Draw calls / state changes por elemento UI (SetShader + StartPrimitive + PushPoint + FlushPrimitive x ~100/frame).
  2. Overdraw / blending de texturas animadas (movie/video/theora) em resolucao alta.
  3. CPU-side vertex construction (PushPoint com transformacoes).
  4. Shader compilation / switching (pipeline stalls em mobile GPU).
- Alinhado com o launcher: pre-compilacao de shaders OpenGL ES + conversao ASTC offline atacam 1 e 4 sem tocar em traversao de textura.
- Proximo passo UNICO (proximo bloco): profiling dirigido do frame budget UI para confirmar onde os 25ms realmente vao, ANTES de otimizar qualquer coisa. Nao cravar alvo sem medir.

### Piso
- B3 = 304d95777. Observador = 1fc452e9b. Cache falho = 931e40a70. Rollback/veredito = f4d8f244e.
- Evidencias no disco: option_b_api_discovery.txt, option_b_include_body_check.txt, option_b_dxu_pass_check.txt, option_b_dxu_copy_resptr_check.txt, diag_patch2_cache_fail_compact.txt, backups .bak_*.

## [2026-12-22] Bloco MEDICAO ORIGEM CONFIRMADA — Opencode fechou origem das tags UI_MS/MENU_MS/SUBMS/PHASEMS no src atual; TRACY_ATIVO=NAO no Android; recomendacao A (reusar tags existentes); proximo bloco = instalar APK do rollback e coletar metricas
FOCO (1 problema): registrar o veredito frio do Opencode que confirma a baseline B3 como metodo replicavel (nao registro solto), antes de medir.

### Veredito Opencode (read-only, disco vivo, HEAD/remote c37f72fde, working tree limpo)
- Q1 origem das tags (todas PRESENTES no src atual, emitem a cada 1s, sem alterar render):
  - UI_MS: src/xrGame/MainMenu.cpp:551. Contexto: loop de UI do menu principal. Campos: ppstart_ms, dialogs_ms, font_ms, ppstop_ms, ui_total_ms.
  - MENU_MS: src/Layers/xrRender_R2/r2_R_render.cpp:212. Contexto: render de menu (R2). Campos: ui_ms, pp_ms, comp_ms, total_ms, menu_draws, menu_verts, texbinds, setrt, statechg.
  - SUBMS: src/xrEngine/device.cpp:304. Contexto: sequencia/frame do device. Campos: seq_ms, mid_ms, tail_ms, sum_ms.
  - PHASEMS: src/xrEngine/device.cpp:374. Contexto: phase meter do device (DoRender). Condicao: phase_meter_enabled (rsShowFPS ou -phase_meter). Campos: total_ms, seqframe_ms, dorender_ms, rest_ms.
- Q2 TRACY_ATIVO = NAO. Evidencia: CMakeLists.txt:23 option(XRAY_ENABLE_TRACY ... OFF); cmake/XRay.Build.cmake:20 define TRACY_ENABLE somente se XRAY_ENABLE_TRACY verdadeiro; sem override Android; entry_point.cpp:47 usa #ifdef TRACY_ENABLE (sem efeito sem a flag). Build Android compila com Tracy desligado por padrao.
- Q3 RECOMENDACAO: A. Reusar as tags existentes UI_MS/MENU_MS/SUBMS/PHASEMS. Ja estao no src, emitem a cada 1s sem alterar render/visual, e sao exatamente a fonte das metricas oficiais da baseline B3. Tracy inativo no Android (B exigiria tocar build); C adicionaria novo risco de alterar render. A tem menor risco e maior fidelidade a B3.

### O que isso muda
- A baseline B3 (dialogs=25.32 / ui=25.51 / total=26.08 / seq=26.39 / sum=28.23; tail5 23.36 / 23.54 / 24.07 / 24.40 / 26.20) deixa de ser "registro solto" e passa a ser METODO REPLICAIVEL: rodar o build B3 puro, navegar nos menus por >=1s, extrair as quatro tags, comparar contra os numeros registrados.
- Confirmado por amostras de log antigo: [UI_MS] dialogs_ms=25.50 ui_total_ms=25.51; [MENU_MS] ui_ms=25.32 total_ms=25.90; [SUBMS] sum_ms=26.08; [PHASEMS] dorender_ms=28.23.

### Dependencia de seguranca antes de medir
- Para medir o B3 puro, o APK instalado deve ser o do rollback (f4d8f244e / c37f72fde, equivalentes em codigo; so o MP mudou). O APK atualmente instalado e o do cache quebrado (931e40a70). Coletar contra o APK do cache mediria o cache, nao o B3.
- Ordem obrigatoria: (1) registrar este veredito (doc-only, este commit); (2) usuario instala APK do rollback via Actions verde; (3) proximo bloco: coleta de metricas com as tags existentes, comparando contra a baseline.

### Proximo passo UNICO (proximo bloco, apos instalar APK do rollback)
- Coletar [UI_MS]/[MENU_MS]/[SUBMS]/[PHASEMS] do build B3 puro instalado, navegar main/Load/Options por >=1s, extrair as metricas, comparar contra a baseline registrada. NAO cravar delta sem confirmar que o APK medido e o rollback B3. NAO otimizar antes de saber onde os 25ms vao.

### Piso
- B3 = 304d95777. Observador = 1fc452e9b. Cache falho = 931e40a70. Rollback/veredito = f4d8f244e. Opcao B fechada = c37f72fde. Este bloco = novo commit doc-only sobre c37f72fde, alterando somente MASTER_PLAN.md.
- Evidencias no disco: tracy_and_baseline_origin.txt, profiling_discovery.txt, option_b_dxu_copy_resptr_check.txt, option_b_dxu_pass_check.txt, option_b_include_body_check.txt, option_b_api_discovery.txt, diag_patch2_cache_fail_compact.txt, backups .bak_*.

## Bloco POST-NODISTORT REFUTADO (20261223_232050)

- Teste sem build via `/sdcard/XRay/commandline.txt` adicionando `-nodistort`.
- Command line confirmou `-nodistort`: `cmd_has_nodistort=1`.
- Menu cheio steady: `n=46`, `MENU_MS.ui_ms med=22.72`, `MENU_MS.total_ms med=23.03`, `pp_ms med=0.20`, `comp_ms med=0.09`, `UI_MS.dialogs_ms med=22.57`.
- Baseline anterior: `MENU_MS.ui_ms ~22.5`, `total ~22.9`.
- Veredito frio: **distort global não é o gargalo do menu**. Não gastar build em distort/shader de fundo/pós-processo.
- Problema único atual: mapear `DoRenderDialogs` / UI do menu. Suspeitas com evidência: vídeo/Theora ativo no menu e/ou updates de shader/textura de UI.
- Backlog separado registrado pelo usuário: **Full screen não abre / 1280x720 não centraliza / bordas pretas**. Não misturar com menu 60fps agora.
- Estado: branch tip `6322728db`; commandline.txt restaurado sem `-nodistort`; nenhum push novo.

## Bloco EXT-DEBUG-OFF-STAGE1 (20261223_235802)

- Teste sem build Stage 1: desativar toggles externos de debug/readback.
- Arquivos desativados:
  - `/sdcard/XRay/tests/menu_debug.flag`
  - `/sdcard/XRay/enable_pixelread.txt`
  - `/sdcard/XRay/enable_lightdiag.txt`
- Backup: `/sdcard/XRay/_backup_external_debug_off/20261223_235802`
- Log rotacionado: `/sdcard/XRay/logs/engine_early.log.bak_ext_debug_off_20261223_235802`
- `commandline.txt` não foi alterado.
- Nenhum push, nenhuma build.
- Hipótese: parte do custo/contaminação do menu vem de diagnóstico/readback externo, especialmente `VIDEODIAG`/`glReadPixels`.
- Se menu cair para <=16.67 ms: problema era debug/readback, resolvido sem build.
- Se menu continuar ~22 ms: debug/readback não é o custo principal; próximo Stage 2 testar `-nointro -nogameintro` via commandline.txt, ainda sem build.

## Bloco STAGE2-INTRO-NOBUILD (20261224_000932)

- Stage 1 externo refutado: desligar `menu_debug.flag`, `enable_pixelread.txt`, `enable_lightdiag.txt` nao reduziu `VIDEODIAG` no menu steady e nao melhorou o menu.
- Stage 2 sem build: restaurar toggles externos e adicionar apenas `-nointro` e `-nogameintro` em `/sdcard/XRay/commandline.txt`.
- Backup commandline: `/sdcard/XRay/commandline.txt.bak_stage2_intro_20261224_000932`
- Backup log: `/sdcard/XRay/logs/engine_early.log.bak_stage2_intro_20261224_000932`
- Nenhum push, nenhuma build, nenhuma alteracao de source.
- Hipotese: o custo/contaminacao do menu vem de video/Theora/intro rodando durante o menu.
- Se `VIDEODIAG_last2000` cair e menu cair para <=16.67 ms: prova sem build de que era intro/video.
- Se `VIDEODIAG_last2000` cair mas menu continuar ~22 ms: video parado, mas custo real permanece em UI/render; proximo passo sera instrumentacao fina ou parar menu.
- Se `VIDEODIAG_last2000` continuar alto: flags nao pararam o video; procurar outro vetor externo ou decidir build minima.

## Bloco STAGE2-INTRO-FAIL (20261224_001934)

- Stage 2 sem build adicionou `-nointro` e `-nogameintro` via `/sdcard/XRay/commandline.txt`.
- Command line confirmou as flags no log: `log_has_nointro=1`, `log_has_nogameintro=1`.
- O jogo **não chegou no menu cheio**: `menu_full_samples=0`, `ui_full_samples=0`, `log_lines=1305`.
- Sentinel do log de falha: `VIDEODIAG=0`, `DBG-VTX=0`, `GL_MENU_DIAG=6`, `GLES-STUB=3`.
- Portanto Stage 2 **não é evidência de performance**: não provou nem refutou vídeo/Theora como custo do menu.
- Ação imediata: preservar log de falha, restaurar `commandline.txt` para estado pre-Stage2, rotacionar log atual, forense read-only do motivo do boot falho.
- Log de falha preservado em: `/sdcard/XRay/logs/engine_early.log.bak_stage2_fail_20261224_001934`
- Relatório de forense: `stage2_fail_recovery_forensics.txt`
- `commandline.txt` restaurado sem `-nointro`/`-nogameintro`.
- Nenhum push, nenhuma build, nenhuma alteração de source.
- Próximo passo: confirmar que o jogo volta a abrir após restore; analisar log de falha antes de qualquer novo teste de intro/video.

## Bloco MICRO-VIDEO-MENU-DIAG (20261224_131551)

- Ultracompacto anterior: `VIDEO_SUSPEITO_REAL | MENU_CARO_UI_DIALOGS | HA_TOGGLES_CANDIDATOS`.
- Log atual last2000: video=104 upload=28 decode=20 readback=28 gl_diag=0 menu=31 ui=31.
- `skipped=0` no compact anterior: este log não mostra skip de intro; há tráfego Theora real no fim do log.
- Ação: micro-forense read-only para identificar emissores unconditional/gated antes de qualquer build.
- Relatório: `micro_video_menu_diag.txt`.
- Nenhum push, nenhuma build, nenhuma alteração de source.

## Bloco MICRO-VIDEO-GATE-CORRELATION (20261224_132941)

- Foco: menu 60 fps.
- Log atual last2000: video=104 upload=28 decode=20 readback=28 menu=31.
- Emissor identificado: `src/Layers/xrRenderGL/glSH_Texture.cpp`.
- Acao: micro-forense read-only para ver se `log_this_frame`/`readback`/`upload` e incondicional ou gated.
- Relatorio: `micro_video_gate_correlation_short.txt`.
- Nenhum push, nenhuma build, nenhuma alteracao de source.

## Bloco STAGE4-REFUTADO-RESTORE (20261224_141132)

- Stage 4 collect: `VIDEO_AINDA_ATIVO | MENU_CONTINUA_CARO`.
- Evidencia: desativar assets `.ogm/.ogv/.theora` externos nao parou Theora upload/decode/readback e nao melhorou menu cheio.
- Conclusao fria: busca externa de video esta encerrada. O custo do menu esta em `DoRenderDialogs` / UI, nao em asset externo simples.
- Acao imediata: restaurar arquivos renomeados Stage3/Stage4, rotacionar log, mapear read-only caminho UI/dialogs.
- Restore script: `none`
- Remaining off: 0
- Log backup: `/sdcard/XRay/logs/engine_early.log.bak_stage4_refutado_restore_20261224_141132`
- Relatorio: `stage4_refutado_restore_ui_map.txt`
- Nenhum source alterado, nenhum push, nenhuma build.
- Proximo passo: UMA patch de instrumentacao fina em DoRenderDialogs/UIStatic/dxUIRender/font/state, sem otimizacao cega. Antes de aplicar/build, propor diff e pedir autorizacao.

## Bloco DLGMS-COMMIT-PUSH (20261228_124931)

- Foco: menu 60 fps.
- Patch local aplicada: instrumentacao [DLGMS] em `CDialogHolder::DoRenderDialogs()`.
- Backup: `src/xrGame/UIDialogHolder.cpp.bak_dlgprobes_20261228_124931`
- Branch de diagnostico: `diag/dlgms-menu60-20261228_124931`
- Commit esperado: somente `src/xrGame/UIDialogHolder.cpp`.
- Objetivo da build: identificar quais janelas UI consomem `dialogs_ms` (~22 ms).
- Nenhum push para `limpeza/blocos`. Nenhuma otimizacao de render. Nenhum change em commandline/ltx/assets.

## Bloco CUIDLG-MOVIE-CULPADA (20261228_140626)

- Foco: menu 60 fps.
- [DLGMS] agregado: CUIDialogWndEx = culpada (12.55 ms/frame media, 100% dos frames).
- Leitura fria do ULTIMO bloco (Main menu steady): total_draw/frame ~24.37 ms, windows=2 (CUIDialogWndEx + msg_box~0). Logo CUIDialogWndEx ::Draw() ~24 ms/frame = praticamente todo dialogs_ms (23.71). Culpa absoluta, nao parcial.
- Theora ainda ativo no mesmo last2000 (upload=34 decode=24 readback=34): hipotese fria = CUIDialogWndEx desenha o backdrop de movie/Theora do MENU (nao intro). Por isso Stage4 (renomear .ogm) nao parou: o movie do menu vem de outro caminho/asset.
- Acao: mapeamento read-only de CUIDialogWndEx::Draw() + movie backdrop + gates (core.params/ltx/console). Relatorio: cuidlg_movie_map.txt
- Se houver gate externo -> teste sem build. Senao -> proxima build cirurgica para gatear SO o movie do menu (nao intro).
- Nenhum push, nenhuma alteracao de source, nenhuma build ainda.

## Bloco CUIDLG-CORRECAO-GATES (20261228_140936)

- Correcao fria: os `gate_core=2` do bloco anterior eram apenas `-video_diag` (log), NAO desligam Theora. Logo NAO ha teste sem build para movie do menu.
- Culpa absoluta confirmada: `CUIDialogWndEx::Draw()` = 24.22 ms/frame no Main menu steady.
- Suspeito duplo dentro dos 24 ms: (A) backdrop Theora do menu (itens video_window/video_water_crop shader hud\\movie); (B) readback/FBO de诊断 possivelmente incondicional (loga zeros mas pode pagar glReadPixels+FBO churn todo frame = GPU stall).
- Acao: leitura do corpo real de CUIDialogWndEx (metodos/Draw) + gate real do readback em glSH_Texture.cpp 150-275 + quem referencia movie no src + XML do menu. Relatorio: cuidlg_draw_and_rb_gate.txt
- Nenhum push, nenhuma alteracao de source, nenhuma build.

## Bloco DLGFIX1-DIAG-GATE-DRYRUN (20261228_141657)

- Foco: menu 60 fps. CULPADA: `CUIDialogWndEx::Draw()` ~24.22 ms/frame (Main menu steady).
- Causa raiz fria (revisao glSH_Texture.cpp 150-275): bloco `if (telemetry.y_ptr)` roda INCONDICIONAL todo frame do Theora do menu, pagando (1) loop CPU avgY, (2) FBO gen/bind/`glCheckFramebufferStatus`/delete, (3) re-bind. O `glReadPixels` real ja e gated por MenuDebug (roda <=3x), por isso o readback loga zeros enquanto o churn de FBO e pago a toa = gambiarra de diagnostico virou gargalo.
- PATCH 1 (proposto, dry-run): gatear o bloco por `log_this_frame` (`if (log_this_frame && telemetry.y_ptr)`). NAO toca no glTexSubImage2D real (upload funcional do video). Remove so o overhead de debug incondicional.
- Diff salvo em `dlgfix1_patch.diff`. Nenhum arquivo editado, nenhum commit, nenhum push, nenhuma build.
- Plano: autorizar -> aplicar local -> commit/push na branch diag -> rebuild Android -> medir. Se menu cair => era diagnostico. Se nao cair mas upload/decode real persistir => PATCH 2 (gate movie do menu, nao intro).

## Bloco DLGFIX1-DRYRUN-V2 (20261228_141900)

- Dry-run v1 falhou por whitespace: anchor tinha 12 espacos, real e 8 (confirmado pelo repr). Nada editado.
- Dry-run v2 corrige anchor para 8 espacos e adiciona prova de cirurgia (hunks=1, minus=1, plus=3) + checagem de que glTexSubImage2D nao cai dentro do gate.
- Decisao tecnica inalterada: bloco `if (telemetry.y_ptr)` e 100% diagnostico; gate por `log_this_frame` e seguro.
- Nenhum arquivo editado, nenhum commit, nenhum push, nenhuma build.

## Bloco DLGFIX1-APPLIED (20261228_142441)

- Foco: menu 60 fps. PATCH 1 APLICADO na branch diag (commit 9f24f600c).
- Mudanca cirurgica: `if (telemetry.y_ptr)` -> `if (log_this_frame && telemetry.y_ptr)` em glSH_Texture.cpp.
- Efeito: o bloco de diagnostico (loop CPU avgY + FBO gen/bind/glCheckFramebufferStatus/delete) so roda nos frames de log (1 a cada 30), nao todo frame. Upload real (glTexSubImage2D) intacto.
- Backup: `src/Layers/xrRenderGL/glSH_Texture.cpp.bak_dlgfix1_20261228_142441`
- Staged cirurgico: somente o .cpp (MASTER_PLAN.md ficou local, nao committado).
- Push: ok=1
- Proximo: disparar Android na branch diag pelo browser (Actions -> Android -> Run workflow -> diag/dlgms-menu60-20261228_124931). Medir [DLGMS] de novo.
  - Se dialogs_ms cair => era gambiarra de debug, causa raiz fechada.
  - Se continuar caro com [VIDEODIAG] upload/decode real persistindo => PATCH 2 (gate movie do menu, nao intro).

## Bloco DLGFIX1-MEDICAO-ANTES-DEPOIS (20261228_144530)

=== COMPARACAO ANTES(#228) vs DEPOIS(#229) ===
campo                 antes     depois    delta
CUIDialogWndEx last      24.22     24.62    +0.40
CUIDialogWndEx agg/f     12.55     13.02    +0.47
MENU_MS.ui_ms med        23.93     23.09    -0.84
MENU_MS.total_ms med     24.23     23.41    -0.82
UI_MS.dialogs_ms med     23.71     23.01    -0.70
VIDEODIAG last2000 up       34        29
VIDEODIAG last2000 de       24        20
VIDEODIAG last2000 rb       34        29
ultimo_bloco: name=CUIDialogWndEx windows=2
meta_60fps <= 16.67 ms

=== VEREDITO ===
>>> GATE_SEM_EFEITO_NO_DRAW: CUIDialogWndEx ~24.62 ms (antes 24.22). O churn nao era o custo do Draw().
>>> O [VIDEODIAG] caiu no last2000 (gate pegou), mas o menu nao melhorou => custo e o upload/decode Theora real do menu. Proximo: PATCH 2.

- Baseline #228 (so [DLGMS]): CUIDialogWndEx last=24.22 / dialogs=23.71 / VIDEODIAG last2000 up/dec/rb=34/24/34.
- Build #229 = [DLGMS] + PATCH 1 (gate por log_this_frame). Relatorio: dlgfix1_compare.txt
- Nenhum push, nenhuma alteracao de source alem do que ja estava committado.

## Bloco CUIDLGEX-WINDOW-MAP (20261228_145023)

- Foco: menu 60 fps.
- PATCH 1 resultado: gate do diagnostico por `log_this_frame` reduziu logs, mas NAO reduziu `CUIDialogWndEx::Draw()` (~24.22 -> ~24.62 ms). Diagnostico incondicional refutado como custo principal.
- Estado atual: build #229 = [DLGMS] + PATCH 1; HEAD local `9f24f600c`; src limpo.
- Hipotese restante: custo real esta no caminho de render da janela `CUIDialogWndEx`, provavelmente backdrop Theora/movie ou filhos UI que usam `video_window`/`video_water`/`hud/movie`.
- Acao: mapa read-only de source/gamedata/assets para identificar exatamente a janela e os assets/shaders. Relatorio: `cuidlgex_window_map.txt`.
- Nenhum source alterado, nenhum push, nenhuma build.

## Bloco DLGFIX2-TRUTH-PROBE (20261228_145630)

- Foco: menu 60 fps.
- Correcao fria da instrumentacao: `CUIDialogWndEx` e classe base de TODAS as janelas de script (nome fixo no ctor). O `[DLGMS]` agrega por nome => os 24.62 ms podem ser soma de varias janelas. Instrumentacao atual cega para janelas individuais.
- Contradicao aberta: mapa secao4 = nenhum .ogm ativo no disco, mas log #229 ainda tem Theora upload=29. Preciso resolver antes de PATCH 2.
- Acao: probe frio read-only (disco video_window*/.ogm/.pack + runtime LOAD name=/DBG-VTX movie + quem cria CUIDialogWndEx no menu + configs ampliados). Relatorio: dlgfix2_truth_probe.txt
- Branching de decisao (sem achismo):
  - Se runtime carrega video_window.ogm E disco tem o arquivo => backdrop do menu; PATCH 2 = gate movie so no menu (dry-run antes).
  - Se runtime carrega Theora mas disco nao tem .ogm ativo => empacotado/outro caminho; localizar emissor real antes de gatear.
  - Se CUIDialogWndEx for agregado de varias janelas de script => melhorar [DLGMS] para logar ponteiro/ID (outro build), NAO otimizar as cegas.
- Nenhum source alterado, nenhum push, nenhuma build.

## Bloco DLGFIX2-DB-VIRTUAL-CORRECAO (20261228_151028)

- Foco: menu 60 fps.
- CORRECAO DO MODELO MENTAL (usuario): os `.ogm` do backdrop do menu NAO estao extraidos fisicamente em gamedata; estao DENTRO dos `.db`/FS virtual do X-Ray. O caminho `\storage\...\gamedata\textures\ui\video_window.ogm` no log e o caminho LOGICO interno, nao arquivo em disco.
- ERRO MEU ASSUMIDO: inferi "acesso Termux quebrado" pelo find vazio; o find vazio era a verdade (nao ha .ogm fisico). Erro adicional: procurei .pack/.game/.zip/.xdb/.bundle mas nao .db, entao o find de empacotados tambem voltou vazio.
- IMPLICACAO: gate por arquivo fisico e inviavel (Stage3/4 fadados a falhar nesse vetor). Unico controle que independe do empacotamento = SOURCE/CONFIG (cvar/console/Core.Params/LTX).
- Acao: confirmar empacotamento via rg -a nos .db + mapear gate do movie do menu no SOURCE. Relatorio: dlgfix2_db_and_source_gate.txt
- Branching:
  - Se houver cvar/console/LTX/Core.Params gate => teste SEM build, medir.
  - Senao => PATCH 2 cirurgica no source (forcar default/pular static movie SO no menu, nao intro), dry-run antes.
- Nenhum source alterado, nenhum push, nenhuma build.

## Bloco DLGFIX2-GATE-FECHADO-SEM-EXTERNO (20261228_155904)

- Foco: menu 60 fps.
- DECISAO FECHADA: gate real do movie = dxUIRender.cpp:176-188 (use_movie = (v_dev>=v_need) && FS.exist(...".ogm")). NAO ha cvar/console/Core.Params/LTX que desligue movie (lista completa de Core.Params verificada: nenhum controla movie/video/background).
- Logo: NAO ha teste sem build. Unico caminho = PATCH 2 no source: forcar use_movie=false SO no menu (nao intro), para os 3 backdrops (video_window/video_water/video_voroni) cairem para shader default (estatico) e matarem CTheoraSurface decode+upload por frame.
- Modelo mental confirmado: .ogm do menu dentro dos .db (FS virtual); packed_files=76; renomear arquivo fisico jamais pararia o movie.
- Acao: probe read-only do corpo de UpdateShaderName + flag de menu (Device.gm.m_menu / IsMenu / g_pMainMenu) para desenhar diff cirurgico. Relatorio: dlgfix2_menu_flag_probe.txt
- Proximo: com o flag, montar diff do PATCH 2 e mostrar ANTES de aplicar (autorizacao). Se nao houver flag limpo de menu, avaliar alternativa (gate por contexto de render do menu).
- Nenhum source alterado, nenhum push, nenhuma build.

## Bloco DLGFIX2-THEORA-GATE-PROBE (20261228_160831)

- Foco: menu 60 fps.
- Alavanca do shader confirmada: dxUIRender::UpdateShaderName (use_movie = v_dev>=v_need && FS.exist .ogm). Flag de menu existe: g_pGamePersistent->m_pMainMenu->IsActive() / CMainMenu::IsActive().
- Incognita 1 (bloqueia o diff): o gate do Theora upload/decode e o SHADER movie ou a EXTENSAO .ogm da textura? Se for extensao, forcar default NAO mata decode+glTexSubImage2D por frame.
- Incognita 2 (bloqueia o diff): dxUIRender.cpp (camada render) pode incluir GamePersistent/MainMenu sem ciclo? Se nao, usar flag global g_ui_menu_active setado em CMainMenu::Activate/IR_OnActivate/IR_OnDeactivate.
- Confirmacao fria: ps_fps_limit_in_menu=60 ja existe (device.cpp:27, rs_fps_limit_in_menu CMD4). O limitador nao e o gargalo; o frame leva ~24ms (>16.67) => cortar trabalho (Theora), nao mexer limitador.
- Acao: probe read-only do gate CTheoraSurface (glSH_Texture.cpp + SH_Texture.cpp) + includes dxUIRender + hook Activate. Relatorio: dlgfix2_theora_gate_probe.txt
- Proximo: com as duas incognitas resolvidas, montar diff do PATCH 2 no LOCAL correto (shader e/ou upload) e mostrar ANTES de aplicar (autorizacao).
- Nenhum source alterado, nenhum push, nenhuma build.

## Bloco DLGFIX2-ALVO-CORRIGIDO-APPLY_THEORA (20261228_161411)

- Foco: menu 60 fps.
- CORRECAO DE ALVO (probe anterior): o gate do Theora e a EXTENSAO .ogm (glSH_Texture.cpp:367 cria pTheora; :74 binda apply_theora; :96/:108/:162 fazem Update+Decompress+glTexSubImage2D por frame), NAO o shader. Forcar default em UpdateShaderName NAO mata o decode/upload. PATCH 2 correto = gatear bind apply_theora (:74) e/ou criacao pTheora (:367) por flag de menu.
- Dependencia link confirmada: dxUIRender nao conhece game logic (0 refs). Caminho limpo = flag global g_ui_menu_active (padrao ps_fps_limit_in_menu em device.cpp:27), setado em CMainMenu::Activate/flActive, lido no gate do Theora.
- Acao: probe read-only da anatomia do PATCH 2 (topo glSH_Texture, bind apply_theora + consumo, assinatura da fn de criacao, padrao do flag em device, bind desktop SH_Texture:65). Relatorio: dlgfix2_patch2_anatomy.txt
- Proximo: com a anatomia, montar diff exato do PATCH 2 (gate no bind/criacao por g_ui_menu_active) e mostrar ANTES de aplicar (autorizacao).
- Nenhum source alterado, nenhum push, nenhuma build.

## Bloco DLGFIX2-DESIGN-CONGELADO-VS-PRETO (20261228_163438)

- Foco: menu 60 fps.
- Anatomia fechou o gate: custo por frame = apply_theora (Update+Decompress+glTexSubImage2D), NAO o bind (PostLoad nao re-roda por frame). Gate correto DENTRO de apply_theora (linha 88+).
- Flag global sem device.h: ENGINE_API bool g_ui_menu_active em device.cpp (padrao g_bRendering:21 / ps_fps_limit_in_menu:27); extern em glSH_Texture.cpp + MainMenu.cpp.
- Hook: 3 escritas de flActive em CMainMenu::Activate (202 TRUE, 241 FALSE, 322 FALSE); leituras 608/621/667 ignoradas. Intro nao tocado (roda antes de Activate).
- TRADE-OFF VISUAL (decisao do usuario): nao ha fallback estatico (log found=0). (A) pular upload => fundo PRETO (3 arquivos, sem header). (B) congelar no 1o frame => fundo PARADO (4 arquivos, +1 bool no header de CTexture). Recomendacao fria: (B) congelado (limpo, sem gambiarra visual).
- Acao: probe read-only do header CTexture (membros pTheora/pSurface/flags) + corpo completo de apply_theora (88-fechamento) + glBindTexture final, para desenhar diff correto de (B) [ou (A)]. Relatorio: dlgfix2_ctexture_header_probe.txt
- Proximo: dry-run do PATCH 2 (mostra diff, nao edita) -> autorizacao -> aplicar -> commit/push -> build -> medir.
- Nenhum source alterado, nenhum push, nenhuma build.

## Bloco DLGFIX2-PATCH2-DRYRUN-CONGELADO (20261228_163845)

- Foco: menu 60 fps.
- CORRECAO header: TextureDescrManager.h era CTextureDescrMngr (regex casou substring), NAO CTexture. Irrelevante: gate congelado nao precisa de membro novo.
- CORRECAO design: corpo de apply_theora mostra glBindTexture(desc,pSurface) na linha 94 ANTES do Update/Decompress/glTexSubImage2D. Logo freeze = return condicionado a g_ui_menu_active entre bind(94) e Update(96). Sem bool no header. 3 arquivos, 0 header.
- PATCH 2 (congelado): device.cpp define ENGINE_API bool g_ui_menu_active=false; MainMenu.cpp extern + set true/false nas 3 escritas de flActive (202/241/322); glSH_Texture.cpp extern + gate if(g_ui_menu_active) return apos glBindTexture. Intro nao tocada (flag falso antes de Activate).
- Risco anotado: ENGINE_API deve resolver em glSH_Texture/MainMenu (cross-module, padrao g_bRendering). Se build reclamar, incluir header de ENGINE_API.
- Dry-run valida unicidade de cada anchor + coerencia bind<gate<update. Diff salvo em dlgfix2_patch2.diff. Nenhum arquivo editado, nenhum commit, nenhum push, nenhuma build.
- Proximo: autorizacao ("aplica") -> apply local (backup .bak) -> commit/push branch diag -> build Android -> medir [DLGMS]/dialogs_ms (esperado cair de ~24.6 para <=16.67).

## Bloco DLGFIX2-BUG-DRYRUN-V1-PRETO (20261228_164317)

- Foco: menu 60 fps.
- BUG ASSUMIDO do dry-run v1 (PATCH 2 congelado): o gate `if (g_ui_menu_active) return;` retorna ANTES do primeiro glTexSubImage2D. Como o menu e a primeira tela, pSurface nunca e populada no menu => risco de fundo PRETO, nao congelado. Validacao de ancora nao pega erro de ordem logica.
- CORRECAO: membro bool m_theora_menu_frozen no header REAL de CTexture; gate v2 = popular 1x no 1o frame do menu, congelar nos seguintes, resetar fora do menu. Intro intacta.
- Acao: probe read-only do header real de CTexture (classe com pTheora E apply_theora, sem substring; o anterior era CTextureDescrMngr) + includers (custo de recompilacao) + confirmar que Load() nao popula superficie (se populasse, v1 nao daria preto). Relatorio: dlgfix2_ctexture_real_header.txt
- Proximo: com o header real, dry-run v2 do PATCH 2 (com membro) -> autorizacao -> apply -> build -> medir.
- Nenhum source alterado, nenhum push, nenhuma build. Dry-run v1 NAO aplicado.

## Bloco DLGFIX2-LOAD-POPULA-REVERTE-PRETO (20261228_165239)

- Foco: menu 60 fps.
- ATUALIZACAO DA HIPOTESE: probe do header real (SH_Texture.h, ECORE_API CTexture, 3 includers) + indicio no Load mostram glTexSubImage2D (abs 435/440) DENTRO do Load, provavelmente no ramo .ogm. Se confirmado no if(.ogm), o Load JA popula pSurface => gate v1 (return apos glBindTexture) = congelado real, SEM preto => v1 (3 arquivos, 0 header) basta.
- Se 435/440 cairem no else (textura normal), ramo .ogm so aloca => v1 daria preto => v2 (4 arquivos) com bool m_theora_menu_frozen em SH_Texture.h (recompilacao trivial: Shader.h, glState.h, R_Backend_Runtime.h).
- Acao: probe read-only da estrutura if/else + corpo critico do Load (numeros absolutos) para decidir v1 vs v2 com DADO, nao suposicao. Relatorio: dlgfix2_load_body_probe.txt
- Proximo: dry-run (v1 ou v2) com diff mostrado ANTES de aplicar -> autorizacao -> apply -> commit/push branch diag -> build -> medir [DLGMS]/dialogs_ms (esperado <=16.67).
- Nenhum source alterado, nenhum push, nenhuma build. Dry-run v1 NAO aplicado ainda.

## Bloco DLGFIX2-V2-CONGELADO-REAL (20261228_165526)

- Foco: menu 60 fps.
- CONFIRMADO PELO CORPO DO Load (abs 367-445): o glTexSubImage2D do Load esta no ramo .ogm mas popula PRETO (0xFF000000u, comentario 'opaque black'). O frame real so vem em apply_theora (Update+Decompress+upload). Logo v1 (return imediato) = PRETO no menu; indicio 'Load popula frame' estava ERRADO.
- DECISAO: PATCH 2 v2 = congelado real. 4 arquivos: SH_Texture.h (+bool m_theora_menu_frozen, recompilacao trivial 3 includers); device.cpp (ENGINE_API bool g_ui_menu_active); MainMenu.cpp (extern + 3 hooks flActive 202/241/322); glSH_Texture.cpp (extern + gate: 1o frame do menu cai e popula, seguintes retornam na superficie bindada, fora do menu reseta). Intro intacta.
- Dry-run v2 valida 4 anchors + coerencias bind<gate<frozen<update e membro-na-classe. Diff salvo em dlgfix2_patch2_v2.diff. Nenhum arquivo editado, nenhum commit, nenhum push, nenhuma build.
- Proximo: autorizacao ('aplica') -> apply local (backup .bak) -> commit/push branch diag -> build Android -> medir [DLGMS]/dialogs_ms (esperado cair de ~24.6 para <=16.67, fundo congelado nao preto).

## Bloco DLGFIX2-V2-UNION-BUG-NAO-APLICAR (20261228_170318)

- Foco: menu 60 fps.
- BUG ASSUMIDO do dry-run v2: o bool m_theora_menu_frozen foi inserido DENTRO do union { u32 m_play_time; u32 seqMSPF; } (SH_Texture.h ~178-181). Unions compartilham memoria => o bool sobrescreveria/leria o mesmo byte de m_play_time (tempo Theora) e seqMSPF (sequencias) => corrupcao silenciosa + NSDMI invalido em union. Validacao de ancora passou porque o texto e unico, mas o LUGAR (union) esta errado. coer_member_in_class so checou 'na classe', nao 'fora do union'. Erro meu de design de validacao.
- DECISAO: NAO APLICAR v2. Membro frozen deve ser membro de dados SEPARADO da classe CTexture, FORA do union. Candidato: logo apos 'CTheoraSurface* pTheora;' (~174), que e fora do union e ligado ao Theora.
- Acao: probe read-only do corpo do header 150-210 + limites do union + contexto pTheora + mapa de ifdef (confirmar pTheora comum a GLES, pois o gate roda em glSH_Texture.cpp/Android) + candidatos de anchor fora do union. Relatorio: dlgfix2_header_union_probe.txt
- Proximo: dry-run v3 com anchor corrigido (membro fora do union) -> mostrar diff -> autorizacao -> apply -> build -> medir.
- Nenhum source alterado, nenhum push, nenhuma build. v2 NAO aplicado.

## Bloco DLGFIX2-V3-ANCHOR-FORA-UNION (20261228_170612)

- Foco: menu 60 fps.
- v3 corrige o bug do v2: membro m_theora_menu_frozen inserido APOS 'CTheoraSurface* pTheora;' (linha 174), FORA do union (178-182). NSDMI valido (membro normal, nao union).
- Confirmado comum a GLES: linhas 171-176 (bind/pAVI/pTheora/m_material/m_bumpmap) nao estao sob #if; conditionalizados so em 153-159 e 188-211. Logo glSH_Texture.cpp (Android) enxerga o membro; sem guard no header.
- Coerencias novas do v3: member_outside_union (idx bool < idx union) + no_ifdef_in_segment (trecho public:->union sem #if) + member_in_class + bind<gate<frozen<update.
- Dry-run v3 salva diff em dlgfix2_patch2_v3.diff. Nenhum arquivo editado, nenhum commit, nenhum push, nenhuma build. v2 NAO aplicado.
- Proximo: se VALIDACAO_OK + 4 coerencias OK + diff com bool apos pTheora, autorizacao ('aplica') -> apply local (backup .bak nos 4) -> commit/push branch diag -> build Android -> medir [DLGMS]/dialogs_ms (esperado <=16.67, fundo congelado).

## Bloco DLGFIX2-V3B-DEPTH-ZERO (20261228_171452)

- Foco: menu 60 fps.
- v3: diff CORRETO (bool apos pTheora, fora do union; gate bind<flag<frozen<update). 3 coerencias estruturais OK. 4a coerencia (no_ifdef_in_segment) FALHOU por BUG NA MINHA VERIFICACAO (string-match frágil do comentario 'public: // Public class members' que nao casou => seg='' => FALHA falsa). O trecho real 162-178 nao tem #if (confirmado pelo mapa de ifdef do probe anterior: linhas 171-176 nao condicionadas).
- v3b: MESMO diff do v3. Substitui a 4a coerencia frágil por checagem DETERMINISTICA de depth pre-processador na linha do bool (#if/#ifdef/#ifndef incrementam, #endif decrementa; depth deve ser 0). Se depth=0, bool comum a GLES/desktop, provado mecanizado sem casar comentario.
- Risco residual (nao de patch, de build): ENGINE_API cross-module (device.cpp -> MainMenu/glSH). Padrao g_bRendering (ENGINE_API bool em device.cpp:21) sugere OK; se build reclamar 'ENGINE_API undeclared', incluir header de ENGINE_API. Detectavel so no build.
- Nenhum arquivo editado, nenhum commit, nenhum push, nenhuma build. v2 e v3 NAO aplicados.
- Proximo: se v3b der TUDO_OK (4 coerencias), autorizacao ('aplica') -> apply local (backup .bak nos 4) -> commit/push branch diag -> build Android -> medir [DLGMS]/dialogs_ms (esperado <=16.67, fundo congelado).

## Bloco DLGFIX2-V3BFIX-SYNTAX (20261228_172114)

- Foco: menu 60 fps.
- v3b anterior abortou com SyntaxError POR MEU TYPO (walrus `coerc :=` solto em `and`, linha duplicada). Abort no parse => NADA foi escrito (nem diff, nem fontes). Estado travado: head 9f24f600c, src limpo.
- v3b-fix: MESMO diff do v3 (ja provado: 3 coerencias estruturais OK + bool apos pTheora fora do union). Correcao apenas da linha `all_ok` (uma atribuicao, sem walrus) para computar a 4a coerencia deterministica (depth pre-processador=0 na linha do bool).
- Depth-zero tambem confirmado manualmente pelo mapa de ifdef (linhas 171-176 nao condicionadas; bool na 175).
- Risco residual (nao de patch, de build): ENGINE_API cross-module (device.cpp -> MainMenu/glSH). Padrao g_bRendering (ENGINE_API bool em device.cpp:21) sugere OK; se build reclamar 'ENGINE_API undeclared', incluir header de ENGINE_API. Detectavel so no build.
- Este e o ULTIMO dry-run. Nenhum arquivo editado, nenhum commit, nenhum push, nenhuma build.
- Proximo: se TUDO_OK (4 coerencias, depth=0), autorizacao ('aplica') -> apply local (backup .bak nos 4) -> commit/push branch diag -> build Android -> medir [DLGMS]/dialogs_ms (esperado <=16.67, fundo congelado).

## Bloco DLGFIX2-APPLIED-V3B (20261228_201044)

- Foco: menu 60 fps. PATCH 2 v3b APLICADO na branch diag (commit 9fc696a39).
- Mudanca: congela backdrop Theora do menu apos o 1o frame. 4 arquivos: SH_Texture.h (+bool m_theora_menu_frozen fora do union, depth0 linha175); device.cpp (ENGINE_API bool g_ui_menu_active); MainMenu.cpp (extern + 3 hooks flActive 202/241/322); glSH_Texture.cpp (extern + gate bind->flag->frozen->update).
- Efeito: 1o frame do menu popula a superficie de verdade; frames seguintes so rebindam e retornam (pulam Update/Decompress/glTexSubImage2D); fora do menu reseta e reanima. Intro intacta (flag falso antes de Activate). Fundo PARADO, nao preto.
- Validacao antes do commit: anchors unicos revalidados; 6 coerencias OK; diff aplicado == dlgfix2_patch2_v3b.diff byte-a-byte + SHA256 match; staged == exatamente os 4 (LC_ALL=C sort).
- Backups: *.bak_dlgfix2_20261228_201044 (4 arquivos, auditoria).
- Staged cirurgico: somente os 4 .cpp/.h (MASTER_PLAN.md, .bak, .diff ficaram de fora).
- Push: ok=1
- Risco residual (so o build revela): ENGINE_API cross-module (device.cpp -> MainMenu/glSH). Padrao g_bRendering sugere OK; se build reclamar 'ENGINE_API undeclared', corrijo incluindo header de ENGINE_API na mesma branch, sem recomecar.
- Proximo: disparar Android na branch diag pelo browser (Actions -> Android -> Run workflow -> diag/dlgms-menu60-20261228_124931), como no #229. Medir [DLGMS]: esperado CUIDialogWndEx Draw cair de ~24.62 para <=16.67 e dialogs_ms <=16.67.
  - Se cair => causa raiz fechada (backdrop movie do menu); tornar gate permanente (merge branch limpa) + reconfirmar 60fps visual.
  - Se nao cair => custo nao era so o Theora do menu; instrumentar gap restante sem chute.

## Bloco DLGFIX2-COMPARE3-230 (20261228_202901)

- Foco: menu 60 fps. Build #230 (commit 9fc696a39) VERDE => risco ENGINE_API refutado.
- Baselines: #228 CUIDialogWndEx last=24.22 / dialogs=23.71 / vid 34/24/34. #229 last=24.62 / dialogs=23.01 / vid 29/20/29.
- Atual (#230 esperado): CUIDialogWndEx Draw <=16.67 e VIDEODIAG last2000 caindo drasticamente (gate congelou apply_theora).
- Discriminacao fria vid_dropped: separa gate-pegou-e-resolveu / gate-pegou-mas-custo-era-outro / gate-nao-pegou.
- Protecao APK-errado: extrai commit do cabecalho do log; se != 9fc696a39, veredito = APK_ERRADO.
- Relatorio: dlgfix2_compare3.txt

=== COMPARACAO #228 vs #229 vs ATUAL ===
campo                 #228      #229      atual     delta_vs_229
CUIDialogWndEx last     24.22    24.62     0.96     -23.66
CUIDialogWndEx agg/f    12.55    13.02     8.80      -4.22
MENU_MS.ui_ms med       23.93    23.09     2.50     -20.59
MENU_MS.total_ms med    24.23    23.41     3.08     -20.33
UI_MS.dialogs_ms med    23.71    23.01    23.01      +0.00
VIDEODIAG last2000 up      34       29        0
VIDEODIAG last2000 de      24       20        0
VIDEODIAG last2000 rb      34       29        1
ultimo_bloco: name=CUIDialogWndEx windows=2
meta_60fps <= 16.67 ms ; commit_no_log=459313384 build_no=0

=== VEREDITO ===
>>> APK_ERRADO: commit no log = 459313384 (esperado 9fc696a39 do #230).
>>> Voce mediu o APK errado (ex.: #229=9f24f600c). Reinstale o APK do build #230, force stop, navegue, rode de novo.

- Nenhum push, nenhuma alteracao de source alem do que ja estava committado (9fc696a39).

## Bloco DLGFIX2-FALSO-POSITIVO-E-CAUSA-RAIZ-FECHADA (20261228_203628)

- Foco: menu 60 fps. Build #230 (commit 9fc696a39) instalado e medido.
- FALSO POSITIVO do coletor compare3: rotulou APK_ERRADO porque `rg -m1 'commit['` pegou o cabecalho do TOPO do log. engine_early.log e ANEXADO (criado uma vez; cabecalho de commit fica no topo = sessao mais antiga #228=459313384). Sessoes #229/#230 anexadas abaixo sem reescrever cabecalho. Erro do MEU script, nao do APK.
- EVIDENCIA TRIPLA de #230 + PATCH2 funcionando: (1) observacao visual do usuario = animacoes estaticas + fps subiu (congelamento exclusivo do v3b; #229 nao congelava); (2) VIDEODIAG tail=0/0/1 (apply_theora congelado; #229 era 29/20/29); (3) ultimo bloco [DLGMS] CUIDialogWndEx Draw=0.96 ms (queda 24.62->0.96, <=16.67).
- VEREDITO REAL: CAUSA_RAIZ_FECHADA. O backdrop Theora do menu ERA o gargalo. dialogs_ms med=23.01 do compare3 era MISTURA do log inteiro, nao da #230.
- Isolamento da sessao #230 (fronteira EXATA): relatorio dlgfix2_session230_final.txt.
- Proximo (proposta, aguardando autorizacao): tornar gate PERMANENTE = merge branch diag/dlgms-menu60-20261228_124931 -> branch limpa, com diff mostrado antes de aplicar; depois reconfirmar 60fps visual estavel no menu.

=== SESSAO #230 ISOLADA vs BASELINES ===
fronteira=EXATA last_commit_no_log=9fc696a39
campo                 #228      #229      #230      delta_vs_229
CUIDialogWndEx Draw     24.22    24.62     0.96     -23.66
MENU_MS.ui_ms med       23.93    23.09     1.54     -21.55
MENU_MS.total_ms med    24.23    23.41     2.02     -21.39
UI_MS.dialogs_ms med    23.71    23.01       NA         NA
VIDEODIAG sessao up        34       29        3
VIDEODIAG sessao de        24       20        0
VIDEODIAG sessao rb        34       29        3
ultimo_bloco: name=CUIDialogWndEx windows=2 window_ms=1001.74 total_draw_ms=75.31
meta_60fps <= 16.67 ms

=== VEREDITO (por DADO da sessão, não por cabeçalho) ===
>>> CAUSA_RAIZ_FECHADA: gate pegou (VIDEODIAG 78->6) e CUIDialogWndEx Draw = 0.96 ms (<=16.67).
>>> O backdrop Theora do menu ERA o gargalo. Confirmado por dado isolado da sessão #230.
>>> Proximo: tornar gate PERMANENTE (merge branch diag -> limpa) + reconfirmar 60fps visual estável.
>>> AVISO GAP: window_ms(1001.74) >> total_draw_ms(75.31): custo FORA dos Draw() (setup RT/state/flush).

- Nenhum push, nenhuma alteracao de source alem do que ja estava committado (9fc696a39).


## Bloco CAUSA-MENU-ABAIXO-60FPS-PAUSA-E-TAREFA-CAMPO (20261228_224132)

- Foco: menu 60 fps. Estado: head 9fc696a39, branch diag/dlgms-menu60-20261228_124931, src limpo.
- PAUSA DECLARADA (decisao do usuario): NAO cravar, NAO merge, NAO cherry-pick, NAO remover, NAO otimizar individual nada ate mapear TODOS os caminhos de custo do menu. Racional: consertar so o Theora e depois descobrir que fonte/state/present tambem pesa = acumular patch caro e gambiarra. Primeiro o MAPA completo, depois a ordem de ataque com dado. Um problema por vez, mas o mapa vem antes.

### CAUSA FECHADA COM DADO (fatia Theora)
- Build #230 (commit 9fc696a39), sessao isolada por FRONTIERA EXATA (cabecalho commit[9fc696a39...] na linha 12533 do engine_early.log):
  - CUIDialogWndEx Draw: 24.62 ms (#229) -> 0.96 ms (#230). MENU_MS.ui_ms med: 23.09 -> 1.54. MENU_MS.total_ms med: 23.41 -> 2.02.
  - VIDEODIAG sessao: up=3 decode=0 readback=3 (assinatura do congelado: 3 texturas populam 1 frame cada e param; zero decode no steady state).
  - dialogs_ms med = NA porque despencou ABAIXO do threshold do filtro (dia>=5) = vitoria, nao ausencia de dado.
- Conclusao: o backdrop Theora do menu (ui\video_window, ui\video_water_crop, ui\video_voroni_crop, shader hud\movie) ERA ~24 ms/frame no caminho apply_theora. Congelado via PATCH 2 v3b (g_ui_menu_active + m_theora_menu_frozen). ISSO E FALLBACK, nao solucao nativa.

### CAUSA ABERTA DO MENU ABAIXO DE 60 FPS (o que AINDA nao achamos)
- O menu INTEIRO nao esta mapeado. A fatia Theora estava; o resto nao.
- GAP observado: ultimo bloco [DLGMS] da #230 mostra window_ms=1001.74 >> total_draw_ms=75.31 (~33 ms/frame wall-clock vs ~2.5 ms/frame de Draw). Isso e custo FORA dos Draw() (setup RT/viewport, flush, present/swapchain, sync) OU idle/vsync normal. NAO cravado.
- Candidatos NAO medidos dentro do caminho por frame do menu:
  1. Sub-partes do proprio Theora (agregado ~24 ms, mas nao quebrado): swap R<->B em CPU (O(w*h)/frame, so __ANDROID__), glTexSubImage2D sincrono (~4.5 MB/frame CPU->GPU com stall), glGetError flush no hot path, Update decode.
  2. Fontes/texto: atlas de fonte, draw de glyphs, CUIFont, shader de fonte.
  3. Geometria/vertices: quads, listas, CreateUIGeom, vertex buffer.
  4. State changes: SetShader, glBindTexture, blend, scissor, viewport, RCache.StateManager.Override*.
  5. Setup de render target / FBO (gen/bind/delete), clear.
  6. Flush/sync/present: glFinish/glFlush/glGetError, swapchain, RenderBegin/End, present.
  7. Script/Lua: callbacks, OnRender, SendMessage por frame.
  8. Outro movie/intro ativo no menu (confirmar que intro nao e tocada pelo gate; mapear se ha outro movie).
- NENHUM desses tem numero ainda. Sao candidatos por leitura de codigo, nao por dado.

### POR QUE O PORT E CARO MESMO COM VIDEO LEVE (resposta a duvida do usuario; Winlator vs Port)
- O decode Theora e LEVE nos dois ambientes (por isso Winlator anima em 100 fps). O custo e o CAMINO pos-decode que o GLES port impoe e o DirectX/Winlator nao:
  - DX/Winlator: LockRect -> decode DIRETO na VRAM (um copy) + shader YUV2RGB na GPU + sync implicita barata.
  - Port GLES: buffer CPU + glTexSubImage2D SINCRONO (stall driver mobile) + swap R<->B em CPU pixel a pixel (so __ANDROID__) + glGetError flush no hot path.
- Evidencia de codigo (comentarios que confirmam workarounds caros, nao solucao): glSH_Texture.cpp Load = "Direct CPU upload path; avoids PBO/BGRA pitfalls on Android GLES"; apply_theora = loop swap R<->B sob #if defined(__ANDROID__). O video e leve; o PORT o tornou pesado ao reimplementar o upload.
- Implicacao: a resolucao NATIVA nao e congelar (fallback). E remover overhead de port (ativar YUV2RGB no GLES, upload assincrono/PBO de verdade, tirar glGetError do hot path) — MAS qual remover depende de dado, nao de chute. Por isso o mapa vem antes.

### TAREFA DE CAMPO (Opencode) — briefing entregue no chat
- Objetivo: mapear TODOS os caminhos de custo de render do menu (nao so Theora), categorizar, ranquear POR EVIDENCIA/DADO (MEDIDO/ESTIMADO/NAO-MEDIDO), comparar com pipeline DX/Winlator, e propor ORDEM DE ATAQUE SEM aplicar nada.
- Restricoes duras: somente leitura/analise/escrita do relatorio. Nenhuma edicao de source, nenhum git commit/push, nenhum build, nenhum merge/cherry-pick, nenhuma aplicacao de patch. Saida deterministica: sem dado => NAO-MEDIDO, nao inventar numero.
- Saída esperada: opencode_menu_cost_map.md no repo (sumario, tabela de categorias ranqueada, seccao overheads port-vs-DX, seccao gap window_ms>>total_draw, seccao ordem de ataque proposta, seccao o-que-nao-da-pra-saber-sem-medir, anexos codigo:linha e log:sessao).
- Execucao: o usuario cola o briefing na SESSAO DEDICADA do Opencode (Termux). O assistente NAO executa o Opencode; entrega o briefing e registra o resultado depois.

### PLACEHOLDER PARA O MAPA COMPLETO
- Quando o relatorio do Opencode voltar, registrar aqui a subseccao "MAPA-COMPLETO-DO-MENU (Opencode)" com as categorias ranqueadas por dado, e SO ENTAO decidir caminhos/ordem de otimizacao (remover overhead de port vs congelar como fallback), sem cravar antes do mapa.
- Nenhum merge/commit/push/build/edicao de source foi feito neste bloco. So append ao MASTER_PLAN.md local.


## Bloco MAPA-COMPLETO-DO-MENU-OPENCODE (20261228_232617)

- Foco: menu 60 fps. Mapa completo de custo de render do menu produzido pelo Opencode (tarefa de campo, somente leitura/analise). Relatorio: opencode_menu_cost_map.md.
- Causa raiz do menu <60 fps AGORA MAPEADA: nao e so o Theora. E uma cadeia de 5 overheads de port (upload sincrono glTexSubImage2D, swap R<->B CPU, glGetError flush, YUV2RGB shader inativo no GLES, sem PBO) + gap present/swapchain. O Theora era o maior (~24 ms), mas o mapa revela outros candidatos.
- Gap window_ms(990) >> total_draw_ms(84) EXPLICADO PARCIALMENTE: H4 (Sleep por ps_fps_limit_in_menu=60, device.cpp:394-395) provavelmente domina; H1/H2 (present/setup RT) ainda nao medidos. Nao e "custo", e limitador de FPS.
- Contradiccao critica: log #230 linha 12737 mostra bShaderYUV2RGB=1, mas xrTheora_Surface.cpp:223 comenta "GLES UI shader does NOT convert YUV->RGB, so we must always take the CPU path" e :260 forca CPU. Se verdade, ativar YUV2RGB no GLES pode ser a correcao mais simples e de maior impacto. Precisa confirmar lendo codigo real.
- Inconsistencia video_window.ogm: 3 OGM carregados, mas so 2 tem apply_theora ativo no log (#1 e #2); video_window (336x176) nao tem VIDEODIAG upload na sessao #230. Pode ser (a) nao toca no menu (so 2 texturas pesam), ou (b) toca mas gate log_this_frame cortou. Precisa verificar com instrumentacao.
- Ordem de ataque proposta pelo Opencode (SEM aplicar): (1) ativar YUV2RGB no GLES, (2) PBO assincrono, (3) remover swap CPU, (4) remover glGetError, (5) investigar present. Mas nao mediu qual sub-parte do Theora domina. Ordem e estimada, nao cravada.
- PROXIMO PASSO (proposto, nao aplicado): bloco de instrumentacao dry-run do apply_theora para separar custo em sub-partes (decode vs swap vs upload vs glGetError). Com diff mostrado antes de aplicar. Isso decide a ordem de ataque com dado, nao estimativa.
- Nenhum source alterado, nenhum commit/push/build/merge. So append ao MASTER_PLAN.md local.

### RELATORIO COMPLETO DO OPENCODE (opencode_menu_cost_map.md)

# Mapa completo de custo de render do MENU — XRay port Android GLES

**Repositório:** ~/xray-16
**Branch:** diag/dlgms-menu60-20261228_124931
**HEAD:** 9fc696a39b3fafec88ed142537d34ae7f0ecc9e2
**Ambiente:** Termux (Android), OpenGL ES 3.2 nativo (Adreno 616), sem Vulkan, sem tradução/emulação gráfica.
**Restrições:** somente leitura/análise. Nenhuma edição de source, build, commit, push, merge ou cherry-pick.

---

## 1. Sumário executivo

O menu do port Android GLES roda abaixo de 60 fps porque o backdrop Theora do menu custa ~24 ms/frame no caminho `CTexture::apply_theora` (`src/Layers/xrRenderGL/glSH_Texture.cpp:89`). Essa é a causa PROVADA por dado e já fechada por fallback (PATCH 2 v3b: `g_ui_menu_active` em `src/xrEngine/device.cpp` + gate em `CMainMenu::Activate` `src/xrGame/MainMenu.cpp:184` + gate em `apply_theora` `glSH_Texture.cpp:100`), que derruba `CUIDialogWndEx.Draw` de 24.62→0.96 ms, `MENU_MS.ui_ms` 23.09→1.54 e `total_ms` 23.41→2.02 (`engine_early.log` build #230, sessão a partir da linha 12533). Esse congelamento É fallback, não solução nativa animando.

O que permanece ABERTO: o mapa completo do menu inteiro, incluindo o gap `window_ms >> total_draw_ms` observado no último bloco [DLGMS] de #230 (linhas 1947-1948: `window_ms=990.70` vs `total_draw_ms=84.32`). A tese principal (não assumida como verdade) é que o vídeo Theora é leve em decode nos dois ambientes; o que pesa no port é o caminho pós-decode imposto pelo GLES (upload síncrono CPU→GPU `glTexSubImage2D` + swap R↔B em CPU pixel a pixel sob `#if __ANDROID__` + `glGetError` flush no hot path), vs `LockRect` direto na VRAM + shader YUV2RGB na GPU no DirectX/Winlator. Cada achado abaixo é classificado [MEDIDO]/[ESTIMADO]/[NÃO-MEDIDO] com rastreabilidade.

---

## 2. Tabela de categorias ranqueada por evidência

| # | Categoria | Mecanismo (arquivo:linha) | Estado | Número | Comparação DX/Winlator | Candidato a remoção nativa? |
|---|-----------|---------------------------|--------|--------|------------------------|-----------------------------|
| 1 | Theora backdrop — decode + upload síncrono | `glSH_Texture.cpp:111-123` (`Update` + `DecompressFrame` + `glTexSubImage2D`); `xrTheora_Surface.cpp:54-330` (decode YUV→RGB CPU) | [MEDIDO] (agregado) | ~24 ms/frame aplicado (PATCH 2 v3b); `VIDEODIAG` upload #1..#390 (log #230 linhas 12809, 12845, etc.) | DX: `LockRect` direto na VRAM + `UpdateTexture` (`SH_Texture.cpp:99-105`), sem cópia CPU intermediária; Winlator roda 100 fps no mesmo vídeo | Sim — upload síncrono + swap CPU são overhead de port |
| 2 | Theora — swap R↔B CPU pixel a pixel | `glSH_Texture.cpp:153-160` (loop `for idx < frame.size()` sob `#if defined(__ANDROID__)`) | [ESTIMADO] | Não separado do upload; frame 432×160 (69120 px) e 576×416 (239616 px) | DX: `LockRect` recebe dados já no formato de destino; sem swap CPU | Sim — overhead de port (`__ANDROID__` only) |
| 3 | Theora — `glGetError` flush no hot path | `glSH_Texture.cpp:173,175,182` (`while(glGetError())`, `err_before`, `err_after`) | [ESTIMADO] | `glErr_before=0x0, glErr_after=0x0` (log #230 linhas 12809, 12845...) | DX: `R_CHK`/`CHK_DX` sem `glGetError` loop; não há equivalente de flush GL | Sim — overhead de port |
| 4 | Theora — FBO gen/bind/readback/delete (diag) | `glSH_Texture.cpp:227-269` (gated `log_this_frame && telemetry.y_ptr`) | [MEDIDO] (gated OFF no #230) | Executado só nos primeiros 5 uploads e múltiplos de 30 (`glSH_Texture.cpp:171`); GPU readback center `raw_bytes=00000000` (log #230 linhas 12817, 12846...) | DX: não há equivalente | Sim — custo diagnóstico, remover/desligar |
| 5 | Theora — YUV2RGB shader inativo no GLES | `hud_movie.s` (`res/gamedata/shaders/gl/hud_movie.s:2` usa `yuv2rgb`); `xrTheora_Surface.cpp:163` (`bShaderYUV2RGB = HWSupportsShaderYUV2RGB()`); `xrTheora_Surface.cpp:260` (`if (!bShaderYUV2RGB || kGlesForceCpuYuv2Rgb)` → CPU path) | [MEDIDO] | `bShaderYUV2RGB=1, kGlesForceCpuYuv2Rgb=0, __ANDROID__=1, XR_PLATFORM_GLES=1` (log #230 linha 12737); decode CPU ativo (`DecompressFrame` linhas 262-289) | DX: shader YUV2RGB na GPU; `DecompressFrame` ramo `else` (linhas 291-328) empacota YUVA direto | Sim — ativar shader YUV2RGB no GLES remove decode CPU |
| 6 | Fontes/texto — atlas de glyphs + draw por string | `src/xrUICore/CUIFont.cpp` (atlas), `CMainMenu::OnRenderPPUI_main` `MainMenu.cpp:533` (`UI().RenderFont()`) | [NÃO-MEDIDO] | `font_ms=0.01` (UI_MS, log #230 linhas 13066, 14484...) | DX: mesmo caminho `dxUIRender`; não sinalizado como caro | Não (baixo custo) |
| 7 | Geometria/vertices — quads, VB, PushPoint | `CUIStaticItem.RenderInternal` (`DBG-VTX` log #230 linhas 12819, 13061...); `RImplementation.Vertex.Unlock` + `RCache.Render` (`r2_R_render.cpp:197-201`) | [NÃO-MEDIDO] | `menu_verts=318.0`, `menu_draws=15.0` (MENU_MS, log #230 linhas 13080, 14485) | DX: equivalente `dxUIRender`; mesma contagem de draws/verts | Não (baixo custo) |
| 8 | State changes — SetShader/bind/blend/scissor | `dxUIRender.SetShader` (`DBG-VTX` repetido, log #230 linhas 12820, 13060...); `MENU_MS` `statechg=15.0`, `texbinds=10.0`, `setrt=3.0` | [NÃO-MEDIDO] | `statechg=15.0`, `texbinds=10.0` (MENU_MS, log #230) | DX: mesma contagem; não sinalizada como cara | Não (baixo custo) |
| 9 | Setup RT / FBO / clear | `u_setrt` (`GL_MENU_DIAG` log #230 linhas 12649-12650, 12728-12729, 13067-12769...); `CHW::Present` `glBindFramebuffer`/`glBlitFramebuffer` (`glHW.cpp:1322,1369-1377`) | [NÃO-MEDIDO] | `setrt=3.0` (MENU_MS); FBO status `0x8CD5` COMPLETE (log #230) | DX: equivalente `SetRenderTarget`; FBO churn não medido | Possível — setup RT não medido isoladamente |
| 10 | Flush/sync/present — swapchain | `CHW::Present` `SDL_GL_SwapWindow` (`glHW.cpp:1380`); `SDL_GL_SetSwapInterval` (`glHW.cpp:32-41`); `ps_fps_limit_in_menu=60` (`device.cpp:27,392`) | [NÃO-MEDIDO] | `window_ms≈990-992` vs `total_draw_ms≈84` (DLGMS, log #230 linhas 1947-1948); `dorender_ms≈5-6`, `rest_ms≈0.2-0.3` (PHASEMS, log #230 linha 1956) | DX: `Present` equivalente; swapchain não instrumentada no port | Sim — present/swapchain é candidato ao gap |
| 11 | Script/Lua — callbacks, OnRender, SendMessage | `CMainMenu::OnFrame` (`MainMenu.cpp:605`); `GSUpdateStatus` GameSpy (`MainMenu.cpp:637`); `ReloadUI` (`MainMenu.cpp:314`) | [NÃO-MEDIDO] | Sem número de Lua por frame no log #230 | DX: mesmo host de script; não sinalizado | Não evidência de custo |
| 12 | Outro movie/intro/cutscene no menu | 3 OGM carregados no menu: `video_voroni_crop`, `video_water_crop`, `video_window` (log #230 linhas 12735, 12825, e busca `LOAD name=.*\.ogm` → 3 hits na sessão #230) | [MEDIDO] (carregamento) | 3 OGM carregados; `video_window` (336×176) listado mas não confirmado a tocar no menu | DX: mesmo conjunto de OGM; não há evidência de intro tocada pelo gate | Não confirmado — `video_window` precisa ser mapeado se toca no menu |

---

## 3. Overheads de port vs DX (lista)

O que o port GLES impõe e o DirectX/Winlator não, com linha de código:

1. **Upload síncrono CPU→GPU via `glTexSubImage2D`** no hot path de cada frame de vídeo: `glSH_Texture.cpp:177-180`. No DX o dado vai direto para a VRAM via `LockRect`/`UnlockRect` + `UpdateTexture` (`SH_Texture.cpp:99-105`), sem cópia de CPU para buffer intermediário.
2. **Swap R↔B em CPU pixel a pixel** sob `#if defined(__ANDROID__)`: `glSH_Texture.cpp:153-160`, loop `for (size_t idx = 0; idx < frame.size(); ++idx)` sobre todo o frame (69120 px para 432×160; 239616 px para 576×416). No DX o `DecompressFrame` empacota direto no formato de destino (`SH_Texture.cpp:102` escreve em `R.pBits`); no GLES o ramo CPU do `DecompressFrame` (`xrTheora_Surface.cpp:260-289`) já produz `color_rgba` e depois `apply_theora` faz um segundo swap CPU (`glSH_Texture.cpp:158`).
3. **`glGetError` flush no hot path**: `glSH_Texture.cpp:173` (`while (glGetError() != GL_NO_ERROR) {}`), `:175` (`err_before`), `:182` (`err_after`). Isso sincroniza o pipeline GL a cada frame de vídeo. No DX não há equivalente (`CHK_DX`/`R_CHK` não fazem `glGetError`).
4. **Força do caminho CPU YUV→RGB no GLES**: `xrTheora_Surface.cpp:222-224` (`kGlesForceCpuYuv2Rgb` comentado como falso, mas o comentário `// GLES UI shader does NOT convert YUV->RGB, so we must always take the CPU path.` na linha 223 indica intenção de CPU forçado) e `:260` (`if (!bShaderYUV2RGB || kGlesForceCpuYuv2Rgb)` → CPU path ativo). O shader `yuv2rgb` existe (`hud_movie.s:2` e `shaderdump_yuv2rgb.ps_4_0`) mas no GLES não é usado para converter no shader; a conversão é feita em CPU. No DX o shader YUV2RGB roda na GPU.
5. **Nenhum PBO (Pixel Buffer Object) para Theora no GLES**: `glSH_Texture.cpp:412` comenta "Direct CPU upload path; avoids PBO/BGRA pitfalls on Android GLES"; `pBuffer = 0` na linha 413. O AVI (Windows only) usa PBO (`glSH_Texture.cpp:510-512`) mas Theora não. Um PBO permitiria upload assíncrono; ausente no port.
6. **Present/swapchain não instrumentada**: `CHW::Present` faz `glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0)`, `glViewport`, `glDisable(GL_SCISSOR_TEST)`, `glBlitFramebuffer`, `SDL_GL_SwapWindow` (`glHW.cpp:1369-1380`). Não há medição de custo do `SDL_GL_SwapWindow` nem do `glBlitFramebuffer` no menu. No DX o `Present` é equivalente mas não separado no `MENU_MS`.

Classificação: todos os itens 1-5 são **overheads de port** (candidatos a remoção nativa, não a congelamento). O item 6 é candidato ao gap `window_ms >> total_draw_ms`.

---

## 4. Gap window_ms >> total_draw_ms — hipóteses com evidência

No #230 (sessão a partir da linha 12533), o último bloco [DLGMS] mostra:

- Linha 1947: `[DLGMS] frames=60 window_ms=990.70 total_draw_ms=84.32 windows=1`
- Linha 1948: `[DLGMS]   #1 name=CUIDialogWndEx sum_ms=84.32 count=60 avg_ms=1.41`
- Linha 1956: `[PHASEMS] frames=60 elapsed_ms=1005 total_ms=6.35 seqframe_ms=0.79 dorender_ms=5.25 rest_ms=0.31`

Interpretação: `window_ms≈990 ms` (tempo de parede de 60 frames) vs `total_draw_ms=84.32 ms` (soma dos `Draw()` das janelas, ~1.41 ms/frame). Gap ≈ 906 ms em 60 frames ≈ ~15 ms/frame fora dos `Draw()`.

Hipóteses (não cravadas, sem medição isolada):

| Hipótese | Evidência | Onde medir |
|----------|-----------|------------|
| H1: Present/swapchain (`SDL_GL_SwapWindow` + `glBlitFramebuffer` + vsync) consome o gap | `CHW::Present` (`glHW.cpp:1306-1408`) executa todo frame; `psDeviceFlags.test(rsVSync)` (`glHW.cpp:32`) pode limitar a 60 fps; `SDL_GL_SwapWindow` não tem cronômetro | Adicionar cronômetro em `CHW::Present` (dry-run) |
| H2: `RenderBegin`/`RenderEnd` setup de FBO/RT fora dos `Draw()` | `u_setrt` aparece entre blocos de draw (`GL_MENU_DIAG` log #230 linhas 13067-12769); `setrt=3.0` em `MENU_MS` (linha 1953) | Cronômetro em `u_setrt`/`CRender::RenderMenu` |
| H3: `seqFrame`/update (GameSpy, Lua) fora do render | `PHASEMS` `seqframe_ms=0.79` (linha 1956) é pequeno; `rest_ms=0.31` pequeno; gap não está aqui | Já medido: não explica o gap |
| H4: `Sleep` por `ps_fps_limit_in_menu=60` (`device.cpp:392`) estica o `window_ms` | `updateDelta = 1000/60 ≈ 16.67 ms`; se `frameTime < updateDelta` há `Sleep` (`device.cpp:394-395`). Isso explica por que `window_ms≈1000` para 60 frames (≈16.6 ms/frame) mesmo com `total_draw_ms` baixo. Não é "custo", é limitador de FPS. | `device.cpp:386-395` |

Conclusão provisória: o gap `window_ms >> total_draw_ms` é provavelmente **H4 (limitador de 60 fps via Sleep) + H1/H2 (present/setup RT não medidos)**, e não custo dos `Draw()`. `total_draw_ms=84.32` já está baixo (~1.4 ms/frame) após o congelamento do Theora. Para animar a 60 fps sem congelar, o alvo é derrubar o custo do Theora (categoria 1-5) para que `total_draw_ms` caia abaixo de ~16 ms/frame e o `Sleep` não domine.

---

## 5. Ordem de ataque proposta (SEM aplicar)

Ordem por impacto estimado, com classificação de certeza. Nada é aplicado neste estágio.

### Passo 1 — Ativar shader YUV2RGB no GLES (remove decode CPU) — [ESTIMADO, alto impacto]
- Alvo: `xrTheora_Surface.cpp:260` (`if (!bShaderYUV2RGB || kGlesForceCpuYuv2Rgb)`) e `xrTheora_Surface.cpp:222-224` (comentário de CPU forçado). Fazer o GLES usar o shader `yuv2rgb` (já compilado, `shaderdump_yuv2rgb.ps_4_0`, `hud_movie.s:2`) para converter YUV→RGB na GPU, eliminando o loop CPU de `DecompressFrame` (linhas 262-289) e o buffer `frame` de `apply_theora` (`glSH_Texture.cpp:119-120`).
- Justificativa: o DX não paga esse loop; o log mostra `bShaderYUV2RGB=1` mas o caminho seguido é CPU (`DecompressFrame` ativo, `VIDEODIAG` com `CPU: avgY=...`). Este é o maior ganho candidato a remoção nativa.
- Risco: requer confirmação de que o sampler/shader no GLES aceita textura YUVA (formato `V,U,Y,A` packado, `glSH_Texture.cpp:144-149`).

### Passo 2 — Substituir upload síncrono `glTexSubImage2D` por PBO assíncrono — [ESTIMADO, alto impacto]
- Alvo: `glSH_Texture.cpp:177-180` (`glTexSubImage2D` síncrono) + `:412` (comentário de ausência de PBO). Introduzir `glBufferData`/`glMapBufferRange`+`glTexSubImage2D` com PBO (o `pBuffer` já existe na classe, usado só por AVI no Windows, linhas 510-512).
- Justificativa: remove o bloqueio CPU→GPU por frame de vídeo. O DX faz `UpdateTexture` direto da VRAM.
- Risco: PBO requer gerenciamento de buffer e sincronização explícita; não medido no port.

### Passo 3 — Remover swap R↔B CPU — [ESTIMADO, médio impacto]
- Alvo: `glSH_Texture.cpp:153-160` (loop sob `#if defined(__ANDROID__)`).
- Justificativa: se o shader YUV2RGB ou o formato de upload for ajustado, o swap deixa de ser necessário. É overhead exclusivo de port (`__ANDROID__` only).
- Risco: depende do formato de textura (RGBA vs BGRA) e do swizzler do shader.

### Passo 4 — Remover `glGetError` flush do hot path — [ESTIMADO, baixo-médio impacto]
- Alvo: `glSH_Texture.cpp:173,175,182`.
- Justificativa: `glGetError` síncrono a cada frame de vídeo é desnecessário no caminho quente. Manter somente em builds de debug.
- Risco: baixo; ganho modesto.

### Passo 5 — Desligar FBO/readback diag (já gated) — [MEDIDO, baixo impacto]
- Alvo: `glSH_Texture.cpp:227-269` (já gated por `log_this_frame && telemetry.y_ptr`, que é falso após os primeiros frames). Confirmar que não custa nada fora dos frames de log.
- Justificativa: no #230 já não paga (apenas #1..#5 e múltiplos de 30). Baixo impacto, mas confirma que não é fonte do gap.

### Passo 6 — Investigar present/swapchain e setup RT (o gap) — [NÃO-MEDIDO]
- Alvo: `CHW::Present` (`glHW.cpp:1306-1408`), `u_setrt` (`GL_MENU_DIAG`), `device.cpp:386-395` (`Sleep` por `ps_fps_limit_in_menu`).
- Justificativa: após derrubar o Theora, o restante do `Draw()` já está em ~1.4-2.0 ms. O gap `window_ms >> total_draw_ms` precisa ser cravo para saber se há present caro ou se é apenas o limitador de 60 fps.
- Deixar como fallback: se o Theora nativo não alcançar 60 fps, o congelamento (PATCH 2 v3b) permanece como fallback de estabilidade.

### O que NÃO atacar primeiro (baixa evidência de custo)
- Fontes/texto (`font_ms=0.01`), geometria (`menu_verts=318`), state changes (`statechg=15.0`, `texbinds=10.0`): já baixos no log #230.
- Lua/GameSpy: sem número de custo por frame; não sinalizado.

---

## 6. O que NÃO dá pra saber sem medir (dry-run, não aplicada)

1. **Custo por sub-parte do `apply_theora`** (decode vs swap vs `glTexSubImage2D` vs `glGetError`): não separado no código; só agregado (~24 ms). Instrumentação: cronômetro (`std::chrono::steady_clock`) em torno de cada bloco de `glSH_Texture.cpp:111-180`, logado por frame.
2. **Custo de `SDL_GL_SwapWindow` / `glBlitFramebuffer` em `CHW::Present`**: não medido. Instrumentação: cronômetro em `glHW.cpp:1306-1408` em torno de cada chamada GL/SDL.
3. **Custo de `u_setrt` / setup de FBO entre draws**: não separado do `Draw()`. Instrumentação: cronômetro em `u_setrt` (arquivo a localizar, chamado por `GL_MENU_DIAG`).
4. **Confirmação de que `video_window.ogm` toca no menu**: 3 OGM carregados (log #230), mas só 2 têm `apply_theora` ativo no log (#1 e #2); `video_window` (336×176) não tem `VIDEODIAG` upload na sessão #230 lida. Instrumentação: rastrear `video_Play`/`CTexture::video_IsPlaying` para `video_window`.
5. **Efetividade do shader YUV2RGB no GLES**: `bShaderYUV2RGB=1` no log, mas o caminho seguido é CPU (`xrTheora_Surface.cpp:260`). Não há medição de quanto o shader economizaria; requer ativar e medir.
6. **Se `ps_fps_limit_in_menu=60` (`device.cpp:27`) + `Sleep` (`device.cpp:394-395`) domina o `window_ms`**: o gap pode ser só o limitador. Instrumentação: desabilitar `Sleep` (apenas medição) e observar `window_ms` vs `total_draw_ms`.

Nenhuma dessas foi aplicada; todas são dry-run propostas.

---

## 7. Anexos

### 7.1 Trechos de código citados

**glSH_Texture.cpp — apply_theora (hot path)**
```
89: void CTexture::apply_theora(CBackend& cmd_list, u32 dwStage)
...
91:     CHK_GL(glActiveTexture(GL_TEXTURE0 + dwStage));
...
95:     glBindTexture(desc, pSurface);
...
100:     if (g_ui_menu_active)
101:     {
102:         if (m_theora_menu_frozen)
103:             return;
104:         m_theora_menu_frozen = true;
...
111:     if (!pTheora->Update(m_play_time != 0xFFFFFFFF ? m_play_time : Device.dwTimeContinual))
112:         return;
...
119:     static xr_vector<u32> frame;
120:     frame.resize(static_cast<size_t>(w) * static_cast<size_t>(h));
121:
122:     int pos = 0;
123:     pTheora->DecompressFrame(frame.data(), 0, pos);
...
143:     GLenum format;
144:     if (pTheora->IsShaderYUV2RGB())
145:     {
146:         format = GL_RGBA;
...
153:     #if defined(__ANDROID__)
154:         // Android GLES: swap R<->B and upload as GL_RGBA
155:         for (size_t idx = 0; idx < frame.size(); ++idx)
156:         {
157:             u32 px = frame[idx];
158:             px = (px & 0xff00ff00u) | ((px & 0x00ff0000u) >> 16) | ((px & 0x000000ffu) << 16);
159:             frame[idx] = px;
160:         }
...
173:     while (glGetError() != GL_NO_ERROR) {}
174:
175:     const GLenum err_before = glGetError();
176:
177:     CHK_GL(glTexSubImage2D(
178:         desc, 0, 0, 0,
179:         static_cast<GLsizei>(w), static_cast<GLsizei>(h),
180:         format, GL_UNSIGNED_BYTE, frame.data()));
```

**glSH_Texture.cpp — Load (sem PBO para Theora)**
```
410:     ClearGLErrors();
411:
412:     // Direct CPU upload path; avoids PBO/BGRA pitfalls on Android GLES.
413:     pBuffer = 0;
...
426:         CHK_GL(glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, ..., 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr));  // GLES
450:             CHK_GL(glTexSubImage2D(GL_TEXTURE_2D, ..., GL_RGBA, GL_UNSIGNED_BYTE, black.data()));     // GLES black init
```

**SH_Texture.cpp — DX equivalente (barato)**
```
99:         R_CHK(T2D->LockRect(0, &R, &rect, 0));
100:         R_ASSERT(R.Pitch == int(pTheora->Width(false) * 4));
101:         int _pos = 0;
102:         pTheora->DecompressFrame((u32*)R.pBits, _w - rect.right, _pos);
103:         VERIFY(u32(_pos) == rect.bottom * _w);
104:         R_CHK(T2D->UnlockRect(0));
105:         R_CHK(HW.pDevice->UpdateTexture(pTempSurface, pSurface));
106:     CHK_DX(HW.pDevice->SetTexture(dwStage, pSurface));
```

**xrTheora_Surface.cpp — CPU YUV→RGB (GLES ativo)**
```
260:         if (!bShaderYUV2RGB || kGlesForceCpuYuv2Rgb)
261:         {
262:             for (u32 h = 0; h < height; ++h)
...
270:             for (u32 w = 0; w < width; ++w)
...
284:                     data[pos] = color_rgba(R, G, B, 255);
```
**xrTheora_Surface.cpp — detecção de shader**
```
163:         bShaderYUV2RGB = GEnv.Render->HWSupportsShaderYUV2RGB();
...
223:     // GLES UI shader does NOT convert YUV->RGB, so we must always take the CPU path.
224:     const bool kGlesForceCpuYuv2Rgb = false;
```

**hud_movie.s (res/gamedata/shaders/gl/hud_movie.s)**
```
2: 	shader:begin	("stub_notransform_t","yuv2rgb")
```

**device.cpp — Sleep por fps limit in menu**
```
27:int ps_fps_limit_in_menu = 60;
...
391:     else if (Paused() || g_pGameLevel == nullptr)
392:         updateDelta = 1000 / ps_fps_limit_in_menu;
393:
394:     if (frameTime < updateDelta)
395:         Sleep(updateDelta - frameTime);
```

**glHW.cpp — Present**
```
1306: void CHW::Present()
...
1322:     glBindFramebuffer(GL_READ_FRAMEBUFFER, pFB);
...
1369:     glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
...
1374:     glBlitFramebuffer(...);
1380:     SDL_GL_SwapWindow(m_window);
```

**MainMenu.cpp — Ativate (gate g_ui_menu_active)**
```
204:         g_ui_menu_active = true;
...
235:         Device.seqRender.Add(this, 4);
495: void CMainMenu::OnRender()
...
504:     GEnv.Render->RenderMenu();
```

**UIDialogHolder.cpp — DLGMS (medição de Draw das janelas)**
```
230:         Msg("[DLGMS] frames=%u window_ms=%.2f total_draw_ms=%.2f windows=%u",
...
238:             Msg("[DLGMS]   #%u name=%s sum_ms=%.2f count=%u avg_ms=%.2f",
```

**r2_R_render.cpp — MENU_MS**
```
227:         Msg("[MENU_MS] frames=%u elapsed_ms=%u ui_ms=%.2f pp_ms=%.2f comp_ms=%.2f total_ms=%.2f menu_draws=%.1f menu_verts=%.1f texbinds=%.1f setrt=%.1f statechg=%.1f",
```

### 7.2 Métricas de log extraídas (sessão #230, a partir da linha 12533)

**Carregamento dos 3 OGM (log #230):**
- Linha 12735: `LOAD name=...\video_voroni_crop.ogm frame=432x160`
- Linha 12825: `LOAD name=...\video_water_crop.ogm frame=576x416`
- (busca `LOAD name=.*\.ogm` → 3 hits; terceiro = `video_window.ogm frame=336x176`)

**Detecção de superfície/theora (log #230):**
- Linha 12736: `* GL: Theora video texture enabled: ...\video_voroni_crop.ogm`
- Linha 12737: `TheoraSurface: bShaderYUV2RGB=1, kGlesForceCpuYuv2Rgb=0, __ANDROID__=1, XR_PLATFORM_GLES=1, XR_PLATFORM_ANDROID=1`
- Linha 12818: `* GL: Theora first frame uploaded: 432x160 px=ff66827f`

**VIDEODIAG uploads (log #230) — todos com glErr 0x0:**
- Linha 12809: `Theora upload #1: tm_play=2, d_frame=0, granulepos=8, glErr_before=0x0, glErr_after=0x0`
- Linha 12845: `Theora upload #2: tm_play=2, d_frame=0, granulepos=8, ...`
- Linhas 12997-13000 (aprox): uploads #3..#5 (frame 4,5)
- Uploads continuam #30 (linha ~12997), #60, #90, #120, #150, #180, #210, #240, #270, #300, #330, #360, #390 (conforme extração anterior do log completo)

**Primeiro frame de cada vídeo (decode ativo):**
- Linha 12808: `apply_theora pre_upload w=432 h=160 n=69120` (voroni)
- Linha ~12944: `apply_theora pre_upload w=576 h=416 n=239616` (water)

**MENU_MS / UI_MS / DLGMS — após congelamento (PATCH 2 v3b, log #230):**
- Linha 13080 (frame=2, antes do congelamento total): `MENU_MS ... ui_ms=1025.99 pp_ms=11.78 comp_ms=2.09 total_ms=1039.86` (primeiros frames, Theora ativo)
- Linha 1953 (frame=602, depois congelamento): `MENU_MS ... ui_ms=1.70 pp_ms=0.33 comp_ms=0.19 total_ms=2.21 menu_draws=15.0 menu_verts=318.0 texbinds=10.0 setrt=3.0 statechg=15.0`
- Linha 14485: `MENU_MS ... ui_ms=1.54 pp_ms=0.31 comp_ms=0.16 total_ms=2.02 ... texbinds=10.0 setrt=3.0 statechg=15.0`
- Linha 13066: `UI_MS ... dialogs_ms=1025.73 font_ms=0.02 ...` (antes)
- Linha 14484: `UI_MS ... dialogs_ms=1.44 font_ms=0.01 ...` (depois)

**DLGMS — gap (log #230):**
- Linha 1947: `[DLGMS] frames=60 window_ms=990.70 total_draw_ms=84.32 windows=1`
- Linha 1948: `[DLGMS]   #1 name=CUIDialogWndEx sum_ms=84.32 count=60 avg_ms=1.41`
- Linha 1956: `[PHASEMS] frames=60 elapsed_ms=1005 total_ms=6.35 seqframe_ms=0.79 dorender_ms=5.25 rest_ms=0.31`

**FPS (log #230):**
- Linha 1951: `[FPSMETER] frame=1142 avg_fps=59.70 window_ms=1005 frames_in_window=60 ema_fps=59.09`

**Outras sessões (para contraste, não parte da medição principal #230):**
- Build #228 (commit 459313384, linha 5): sem congelamento; `MENU_MS ui_ms≈1022`, `FPSMETER avg_fps=0.38` (linha 515).
- Build #229 (commit 9f24f600, linha 6929): sessão intermediária.

---

**Fim do relatório.** Nenhuma alteração foi feita ao source, nenhum build/commit/push realizado. Validação de compilação cabe ao GitHub Actions.


## Bloco MATRIZ-REAL-CAMINHOS-OPTIMIZACAO-MENU (20261229_214154)

- Foco: menu 60 fps. Matriz real de caminhos de otimizacao do menu, corrigida com dado do probe dlgfix2_menu_paths_probe.txt. Nenhum source alterado, nenhum build, nenhum commit/push/merge.
- CORRECOES FRIAS DO OPENCODE (com dado):
  1. YUV2RGB esta ATIVO no GLES (bShaderYUV2RGB=1, kGlesForceCpuYuv2Rgb=0). O CPU path esta DESATIVADO. O Opencode errou ao classificar como "inativo -> decode CPU".
  2. Swap R<->B CPU nao roda (IsShaderYUV2RGB()=true -> format=GL_RGBA, sem swap). O Opencode errou ao listar como custo ativo.
  3. video_window.ogm TOCA no menu (LOAD + apply_theora pre_upload w=336 h=176). Os 3 OGM tem apply_theora. O Opencode errou ao dizer que so 2.
  4. O gap window_ms>>total_draw_ms e o LIMITADOR Sleep(ps_fps_limit_in_menu=60), nao present. FPSMETER confirma ~59 fps com PATCH 2 v3b. O Opencode estava parcialmente certo (H4 domina), mas nao cravou que o menu ja esta em 60 fps.
- MATRIZ REAL (12 caminhos, com estado/custo/otimizacao/instrumentacao):
  | # | Caminho | Estado real | Custo | Otimizacao | Exige instrumentacao? |
  |---|---------|-------------|-------|------------|----------------------|
  | 1 | Theora Update (decode Theora puro) | Ativo, leve | Baixo, nao medido sep. | Nenhum (ja e leve) | Sim, para cravar |
  | 2 | Theora glTexSubImage2D sincrono | Ativo, upload sem swap | ALTO candidato, nao medido sep. | PBO assincrono | Sim, para cravar |
  | 3 | Theora glGetError flush hot path | Ativo | Baixo-medio candidato | Remover/gate do hot path | Nao (claramente desnecessario) |
  | 4 | Theora swap R<->B CPU | DESATIVADO (bShaderYUV2RGB=1) | Zero | Nenhum | Nao |
  | 5 | Theora decode YUV->RGB CPU | DESATIVADO (bShaderYUV2RGB=1) | Zero | Nenhum | Nao |
  | 6 | Present glBlitFramebuffer + SDL_GL_SwapWindow | Ativo, vsync ON | Baixo (FPSMETER ~59 fps) | Nenhum (nao e gargalo) | Sim, para cravar |
  | 7 | Limitador Sleep(ps_fps_limit_in_menu=60) | Ativo, domina o gap | Zero (e o limitador) | Nenhum (funciona como esperado) | Nao |
  | 8 | Fontes/texto | Ativo, font_ms=0.01 | Baixo | Nenhum | Nao |
  | 9 | Geometria/vertices | Ativo, menu_verts=318 | Baixo | Nenhum | Nao |
  | 10 | State changes | Ativo, statechg=15, texbinds=10 | Baixo | Nenhum | Nao |
  | 11 | Lua/GameSpy | Ativo, sem numero | Incerto | Nenhum (sem evidencia) | Sim, se suspeito |
  | 12 | Outro movie/intro | Nao confirmado | Incerto | Verificar | Sim |
- CONCLUSAO FRIA: o unico caminho de otimizacao real do Theora animado e separar Update vs glTexSubImage2D vs glGetError (itens 1-2-3). Os itens 4-5 ja estao desativados. O menu ja esta em ~59 fps com PATCH 2 v3b (item 7 e o limitador, nao gargalo). Os outros caminhos (8-12) sao baixos ou incertos.
- PROXIMO PASSO (proposto, nao aplicado): instrumentacao dry-run do apply_theora para separar custo em Update vs glTexSubImage2D vs glGetError. Com diff mostrado antes de aplicar. Isso decide a ordem de ataque com dado, nao estimativa. Alternativa: remover glGetError do hot path sem instrumentacao (claramente desnecessario), mas ganho incerto.
- Nenhum source alterado, nenhum commit/push/build/merge. So append ao MASTER_PLAN.md local.

## Bloco THEORAPROBE-DRYRUN-INSTRUMENTACAO-APPLY_THEORA (20261229_224223)

- Foco: menu 60 fps. Escolha A: instrumentar apply_theora para separar custo em 6 blocos (upd/alloc/dec/glerr_pre/up/glerr_post), com dado, nao estimativa. Dry-run salvo em dlgfix2_theoraprobe.diff. Nenhum fonte editado.
- O que mede: Update(decode stream), resize(alloc buffer), DecompressFrame(empacota YUVA; com bShaderYUV2RGB=1 NAO converte RGB em CPU), glGetError pre(upload), glTexSubImage2D(upload sincrono), glGetError post. Swap R<->B NAO medido (probe confirmou bShaderYUV2RGB=1 => else nao roda => zero, ja e dado).
- Mecanismo unfreeze: flag OFF por padrao => sem flag, build IDÊNTICO ao #230 (menu congelado, 59 fps). ON via cmdline -theora_probe_unfreeze OU arquivo /sdcard/XRay/theora_probe_unfreeze.flag (touch via Termux). Com ON, o menu ANIMA e o fps CAI no teste (intencional: medimos custo real animado). Build de probe é DIAGNOSTICO, nao final.
- Coerencias validadas: includes(chrono<stdio_helper) < helper_def+uso < gate_off_default < ordem_6_blocos < log_presente_pos_glerr_post < log_acessa_todos_6+total.
- Riscos de compilacao (detectaveis so no build, análogo ao ENGINE_API): std::chrono (C++11+, projeto C++17 => baixo); <cstdio>/FILE/fopen (stddef via stdafx => baixo); pcstr no anonymous namespace (includes topo => baixo); strstr/Core.Params no static init do gate (ja usado p/ video_diag => baixo); fopen em /sdcard/XRay (app ja escreve log la => baixo, scoped storage ok); w,h u32 com %u (ok); escopo dos _tp_ms_* no log (todos nivel funcao => ok).
- Proximo: autorizacao ('aplica') => apply local (backup .bak) + diff SHA match + commit na diag + push => build Android => rodar COM flag (cmdline ou touch) => coletor agrega [THEORAPROBE] por ctx/tex => decide otimizacao nativa: se up domina => PBO assincrono; se glerr domina => remover do hot path; se upd/dec dominam => revisar caminho decode; se alloc domina => buffer reutilizado. Sem flag, o build final mantem congelamento (fallback) OU parte p/ correcao nativa que anima em 60.
- Nenhum source alterado, nenhum commit/push/build/merge neste bloco.

## Bloco THEORAPROBE-APPLIED (20261229_224930)

- Foco: menu 60 fps. THEORAPROBE APLICADO na branch diag (commit e825c4ce2).
- Mudanca: instrumenta apply_theora com 6 cronometros (upd/alloc/dec/glerr_pre/up/glerr_post) + log [THEORAPROBE] por frame (primeiros 5 + a cada 30). Gate unfreeze OFF por padrao: sem flag, build IDENTICO ao #230 (menu congelado, 59 fps). ON via cmdline -theora_probe_unfreeze OU arquivo /sdcard/XRay/theora_probe_unfreeze.flag.
- Validacao antes do commit: 6 anchors unicos revalidados; 6 coerencias OK; diff aplicado == dlgfix2_theoraprobe.diff byte-a-byte + SHA256 match (a60708f0786faf15); staged == exatamente glSH_Texture.cpp.
- Backup: glSH_Texture.cpp.bak_theoraprobe_20261229_224930.
- Riscos residuais (so build/runtime revela): (1) pcstr no anonymous namespace (risco compilacao; fallback: incluir header de pcstr); (2) fopen /sdcard/XRay/ com scoped storage (risco runtime; fallback seguro: se falhar, gate ON = #230).
- Proximo: disparar Android na branch diag pelo browser (Actions -> Android -> Run workflow -> diag/dlgms-menu60-20261228_124931), como no #230. Apos build verde: rodar app COM flag (cmdline ou touch), navegar menu animado ~10s, fechar, coletar [THEORAPROBE] por ctx/tex => decide otimizacao nativa (up domina => PBO; glerr domina => remover hot path; upd/dec dominam => revisar decode; alloc domina => buffer reutilizado).

## Bloco PCSTR-CHECK-ANTES-DO-BUILD (20261229_225248)

- Foco: menu 60 fps. THEORAPROBE committado (e825c4ce2), SHA match OK. Antes de buildar, mediu-se o unico risco de compilacao restante: pcstr no helper tp_path_exists (anonymous namespace).
- INTEGRIDADE: dry-run difflib plus=51 minus=5 vs git diff --stat 49/3 = diferenca de ferramenta de contagem, NAO de conteudo. SHA a60708f0... match prova conteudo identico ao revisado.
- DECISAO: RAMO=SEGURO_VIA_STDAFX. pcstr chega via stdafx/PCH no topo (padrao XRay). Build seguro. Dispara Android direto.
- Relatorio: dlgfix2_pcstr_check.txt
- Nenhum source alterado, nenhum commit/push/build/merge neste bloco (read-only).

## Bloco PCSTR-DEF-PROBE-FECHA-LACUNA (20261230_080230)

- Foco: menu 60 fps. THEORAPROBE committado (e825c4ce2), SHA match. Probe anterior de pcstr deu SEGURO_VIA_STDAFX por INFERENCIA (stdafx no topo), sem confirmar definicao. Lacuna: orig_pcstr_count=0 e grep def em src/xrCore *.h = VAZIO.
- Este probe fecha com PROVA: localiza definicao de pcstr em todo repo (typedef/using/#define, *.h/*.hpp), cruza stdafx.h + includes do topo (1 nivel) + TUs irmaos do mesmo modulo que usam pcstr e compilam.
- RAMO/ACAO: ver secao 5 acima e relatorio dlgfix2_pcstr_def_probe.txt.
- Decisao pendente: se SEGURO_COM_PROVA -> dispara Android direto. Se PROVAVEL_SEGURO_TRANSITIVO -> voce escolhe A (build, risco baixo) ou B (troca preventiva pcstr->const char*, 1 commit cosmético, risco 0). Se RISCO_DEFINICAO_NAO_ACHADA -> troca preventiva obrigatoria (dry-run mini-patch).
- Nenhum source alterado, nenhum commit/push/build/merge neste bloco (read-only).

## Bloco CORE-STRSTR-PROBE-ANTES-DO-BUILD-231 (20261230_080607)

- Foco: menu 60 fps. THEORAPROBE committado (e825c4ce2), SHA match. pcstr provado por irmaos; corregir nota: definicao real e src/xrCore/xr_types.h:23 using pcstr = const char*; o script anterior pegou typedef errado.
- Micro-gate antes do build #231: provar strstr e Core.Params usados no mesmo modulo ou no padrao strstr(Core.Params...).
- RAMO/ACAO: ver secao 6 acima e relatorio dlgfix2_core_strstr_probe.txt.
- Se SEGURO_* -> dispara Android direto. Se PROVAVEL/RISCO -> mini-patch preventivo remove strstr/Core.Params e mantem apenas file flag /sdcard/XRay/theora_probe_unfreeze.flag.
- Nenhum source alterado, nenhum commit/push/build/merge neste bloco (read-only).

## Bloco THEORAPROBE-COLLECT-231 (20261230_114131)

- Foco: menu 60 fps. Build #231 (commit e825c4ce2) verde, APK instalado, flag /sdcard/XRay/theora_probe_unfreeze.flag ativado, menu animado ~10s.
- Coletor [THEORAPROBE] isolou sessao #231 (fronteira por cabecalho commit e825c4ce2) e agregou o custo ANIMADO por bloco (upd/alloc/dec/glerr_pre/up/glerr_post).
- Veredito do coletor (ver abaixo): flag status, tot_mean vs 16.67, bloco dominante global e por textura, correcao nativa sugerida SEM aplicar.

=== SESSAO #231 THEORAPROBE ===
last_commit_no_log=e825c4ce2  rows_total=113  ctx_menu=113  ctx_other=0

=== FLAG STATUS ===
>>> FLAG_ON: ctx_menu=113 (>=10). Temos o custo ANIMADO real do Theora no menu.

=== AGREGADO ctx=menu (custo animado) ===
  upd        mean=14.500 med=15.150 p95=24.162 mn=0.826 mx=29.910 n=113  (74.5% do tot)
  alloc      mean=2.446 med=2.733 p95=4.004 mn=0.001 mx=7.718 n=113  (12.6% do tot)
  dec        mean=2.034 med=2.046 p95=2.881 mn=0.634 mx=4.339 n=113  (10.4% do tot)
  glerr_pre  mean=0.008 med=0.007 p95=0.014 mn=0.003 mx=0.017 n=113  (0.0% do tot)
  up         mean=0.478 med=0.473 p95=0.876 mn=0.111 mx=1.101 n=113  (2.5% do tot)
  glerr_post mean=0.002 med=0.002 p95=0.004 mn=0.001 mx=0.007 n=113  (0.0% do tot)
  TOT        mean=19.468 med=20.522 p95=30.295 mn=1.971 mx=36.942 n=113

=== AGREGADO ctx=other (Theora fora do menu, ex.: intro) ===
  (sem linhas ctx=other)

=== POR TEXTURA ctx=menu ===
  ui\video_voroni_crop (432x160) n=3 tot_mean=9.159 dominante=upd
      upd        mean=3.596 (39.3%)
      alloc      mean=2.758 (30.1%)
      dec        mean=2.509 (27.4%)
      glerr_pre  mean=0.006 (0.1%)
      up         mean=0.289 (3.2%)
      glerr_post mean=0.001 (0.0%)
  ui\video_water_crop (576x416) n=87 tot_mean=23.778 dominante=upd
      upd        mean=17.839 (75.0%)
      alloc      mean=3.081 (13.0%)
      dec        mean=2.279 (9.6%)
      glerr_pre  mean=0.008 (0.0%)
      up         mean=0.569 (2.4%)
      glerr_post mean=0.003 (0.0%)
  ui\video_window (336x176) n=23 tot_mean=4.509 dominante=upd
      upd        mean=3.293 (73.0%)
      alloc      mean=0.001 (0.0%)
      dec        mean=1.045 (23.2%)
      glerr_pre  mean=0.006 (0.1%)
      up         mean=0.162 (3.6%)
      glerr_post mean=0.001 (0.0%)

=== VEREDITO (custo animado ctx=menu) ===
tot_mean=19.468 ms  vs teto_60fps=16.67  vs baseline_agregado_congelado~24
bloco_dominante_global=upd mean=14.500 (74.5% do tot)

>>> NAO_CABE_EM_60_ANIMADO: tot_mean=19.468 > 16.67 (excede 2.798 ms/frame).
>>> Precisa reduzir o dominante (upd, 14.500 ms) em pelo menos 2.798 ms pra caber.

=== CORRECAO NATIVA SUGERIDA (pelo dominante, SEM aplicar) ===
pTheora->Update (extracao/decode do stream) domina -> SURPRESA: o decode NAO deveria ser caro (Winlator anima em 100). Investigar o caminho de Update no GLES vs DX; possivel stall de IO/seek no .ogm.

=== DOMINANTE POR TEXTURA ===
  ui\video_voroni_crop -> upd (mean=3.596, 39.3% do tot dela=9.159)
  ui\video_water_crop -> upd (mean=17.839, 75.0% do tot dela=23.778)
  ui\video_window -> upd (mean=3.293, 73.0% do tot dela=4.509)

=== PROXIMO PASSO (proposto, nao aplicado) ===
>>> Dominante = upd (decode/empacotamento). Proximo: probe adicional separando Update interno (IO vs decode) antes de otimizar; nao cravar PBO se o vilao e decode.
>>> Em todos os casos: o congelamento (PATCH 2 v3b) permanece como FALLBACK se a correcao nativa nao alcancar 60 animado.

- Relatorio: dlgfix2_theoraprobe_collect.txt
- Nenhum source alterado, nenhum commit/push/build/merge neste bloco (read-only).

## Bloco UPDATE-INNER-PROBE-HIPOTESE-IO (20261230_115413)

- Foco: menu 60 fps. Coletor THEORAPROBE (#231) provou: vilao = pTheora->Update (74.5%, mean=14.5 ms), NAO upload (2.5%), NAO glGetError (~0%). PBO refutado como solucao.
- Correlacao com resolucao: water_crop (239k px) upd=17.8 ms; voroni (69k px) upd=3.6 ms; window (59k px) upd=3.3 ms. ~Linear com pixels. NAO e comportamento de decode Theora puro (depende de complexidade, nao resolucao bruta).
- Hipotese forte: Update faz I/O (Seek/Read/GetPacket) no .ogm por frame, via storage Android lento (FUSE/sdcardfs em /storage/emulated/0/). DX/Winlator le uma vez e mantem em memoria. Isso explicaria 14.5 ms e a correlacao.
- Probe read-only leu o corpo de Update, DecompressFrame e Stream para confirmar/refutar. Resultado: ver secao 5 acima e relatorio dlgfix2_update_inner_probe.txt.
- Se HIPOTESE_CONFIRMADA_PARCIAL (I/O dentro de Update): proximo = instrumentar Update interno (Seek vs Read vs Decode) para cravar qual sub-parte domina; depois otimizar I/O (cache em memoria, leitura sequencial, ou mmap).
- Se Update NAO faz I/O direto: proximo = ler corpo completo e chamados para achar o que escala com resolucao (possivel: lock interno, alloc, ou decode com overhead de plataforma).
- Congelamento (PATCH 2 v3b) permanece como FALLBACK. Correcao nativa = eliminar o overhead de I/O ou decode no Update, nao PBO.
- Nenhum source alterado, nenhum commit/push/build/merge neste bloco (read-only).

## Bloco DECODE-INNER-PROBE-CORRECAO-PREMATURO (20261230_115946)

- Foco: menu 60 fps. CORRECAO DE VEREDITO PREMATURO: o probe UPDATE-INNER rotulou 'Update nao faz I/O direto' por procurar I/O no WRAPPER CTheoraSurface::Update (linhas 54-96). Mas Update DELEGA para m_rgb->Decode(tm_play) (linha 90). O I/O/decode esta em CTheoraStream::Decode (xrTheora_Stream.cpp), outro arquivo NAO lido. Hipotese de I/O por frame NAO refutada; relocada para Decode. Vilao de 14.5 ms = a call Decode na linha 90.
- Este probe le o corpo de Decode/ReadData/Load + membros do header e conta tokens decisorios (io/seek_reset/theora_decode/ogg_demux/alloc).
- Tres mecanimos possiveis dentro de Decode (correcoes diferentes): (1) I/O por call (ReadData/Load fazem fread/FS.r_read no .ogm por Decode) => overhead de port, cache/mmap; (2) seek+re-decode desde keyframe (Decode faz Reset/Seek/granule) => decodificacao sequencial; (3) decode real sequencial (so theora_decode, sem I/O/seek inline) => 17.8 ms p/ 1 frame 576x416 e anormal, overhead de plataforma no decoder.
- Veredito por token: ver secao 6 acima e relatorio dlgfix2_decode_inner_probe.txt.
- Congelamento (PATCH 2 v3b) permanece FALLBACK. Correcao nativa = eliminar o mecanismo cravado, NAO PBO (upload=2.5%, refutado pelo coletor #231).
- Nenhum source alterado, nenhum commit/push/build/merge neste bloco (read-only).

## Bloco DEPS-FLAGS-PROBE-LOCAL (20261230_130224)

- Foco: menu 60 fps. CORRECOES ASSUMIDAS: (1) coef 0,019 ms/MB era prova circular (retirado como lei); (2) throttle (A) RETIRADO como solucao real (Theora preditivo, lanco Decode avanca todos os frames -> medio igual, so pico); (3) CPU era Snapdragon 710 / Kryo 385 (nao Cortex-A73); Winlator rapido = nosso build handicappado, nao 'DX mais barato no decode'.
- Dado coletor #231 amarra a hipotese lider do 2o agente: vilao = libtheora lento (upd 74,5%), upload 2,5%, glGetError ~0%. 19 us/MB suspeito p/ libtheora otimizado. Suspeitas em ordem: deps sem -O2 (config ReleaseMasterGold nao propagado a subprojetos FetchContent), nucleo LITTLE, tempo alem do codec.
- Prioridade adotada (usuario): 1) verificar flags + dividir tempo; 2) corrigir flags; 3) thread (B) se ainda pesar; 4) congelado (D) fallback. Pre-decode (C) depriorizado. CAP: depois de flags, PARA o menu e volta p/ iluminacao dinamica em interiores (bloqueador real).
- Este bloco: probe LOCAL read-only das flags de build (custo zero, sem checkout, sem editar). Heuristico; prova final = ler linhas impressas ou compile_commands do CI (item 1 do prompt do agente). Comparou build-files diag vs android-port-glrender read-only (build_differ=differ).
- Risco no prompt do agente sinalizado: branch android-port-glrender vs nossa diag (e825c4ce2) -> usar clone/worktree ou git show (nao checkout na mesma copia); item (3) e edicao de source -> deve seguir dry-run->apply->SHA->build, nao 'um commit' solto.
- Relatorio: dlgfix2_deps_flags_probe.txt. Nenhum source alterado, nenhum checkout/build/commit/push/merge.

## Bloco DEPS-FLAGS-DEFINITION-PROBE (20261230_132248)

- Foco: menu 60 fps. RESPOSTA A PERGUNTA DO USUARIO: nativo NAO ganha do emulado por definicao; ganha se bem compilado. Dado atual (19 us/MB suspeito, decode 74,5%) = nosso nativo HANDICAPPADO, nao 'nativo inerentemente pior'. Meta = liberar potencial e re-medir, nao vencer Winlator por ego.
- CORRECOES DAS FALHAS DO PROBE ANTERIOR: (1) ndebug=0 era FALSO (NDEBUG via generator expression XRay.Build.cmake:18); (2) toolchain_o2=0 era FALSO NEGATIVO (Dependencies.cmake nao e toolchain; NDK toolchain externo nao lido); (3) build_differ incompleto (so xr_3da comparado).
- PISTA DECISIVA NAO SEGUIDA ANTES: CMAKE_*_FLAGS_RELEASEMASTERGOLD era REFERENCIADA (message) mas sua DEFINICAO com -O nao foi lida. IPO=ON (:32) nao salva se compile-time for -O0 (LTO -O0 quase nao otimiza).
- Este bloco le a DEFINICAO: dumps XRay.Build.cmake (1-100), XRay.Compiler.GNULike.cmake (1-220), XRay.Configurations.cmake (1-160); procura set/string FLAGS_RELEASEMASTERGOLD com -O em todo cmake/; le invocacao do cmake no workflow (build-type single, toolchain file, flags extras); compara via git show (sem checkout) Dependencies/Build/GNULike/Configurations entre diag e android-port-glrender.
- Veredito por tree: se def_rm_gold_with_o=1 => HIPOTESE 1 REFUTADA (deps otimizadas) => migra p/ nucleo/tempo => dry-run split interno Decode. Se =0 e global_o2=0 e workflow sem flags extras => HIPOTESE 1 CONFIRMADA no tree (deps -O0) => correcao 1 linha CMake (-O2/-O3 + march/neon p/ RELEASEMASTERGOLD ou forcar global) => re-medir. Ambiguo => CI compile_commands.
- Cap mantido: depois de flags (+corrigir se for o caso) e re-medir, PARA o menu e volta p/ iluminacao dinamica em interiores (bloqueador real de jogabilidade).
- Risco branch: se decisive_differ=differ, a leitura atual pode nao valer p/ android-port-glrender; confirmar na ref dele via git show antes de editar CMake.
- Relatorio: dlgfix2_deps_flags_definition_probe.txt. Nenhum source alterado, nenhum checkout/build/commit/push/merge.

## Bloco THEORA-TARGET-PROBE-SMOKING-GUN-MENU (20261230_133247)

- Foco: menu 60 fps. Probe de definicao (turno anterior) deu FORTE INDICIO de -O0 mas NAO prova, por 2 lacunas: (L1) target theora custom em Dependencies.cmake 121+ nao lido (theora v1.1.1 nao tem CMakeLists; e compilado via target custom); (L2) subprojetos com CMakeLists proprio (SDL2/OpenAL/Vorbis) podem setar -O por-target.
- INSIGHT ESTREITO: o vilao de 19us/MB e libtheora especificamente (theora_decode_packetin no hot path de Decode). ogg=demux barato; vorbis/openal=audio (nao roda no menu); sdl=input/window. NAO sao o gargalo. Por isso fechar o target theora resolve o menu sem CI.
- CORRECAO UTIL: Build.cmake:4 ja tem CMAKE_EXPORT_COMPILE_COMMANDS ON => todo build do CI ja gera build-android/compile_commands.json no configure. Item(1) do prompt do agente e so IMPRIMIR flags por arquivo desse JSON, nao gerar. Ground-truth barata.
- Este bloco: probe read-only do corpo do target theora (Dependencies.cmake 121+), procurando add_library/target_compile_options/-O/march/flto/IPO. Se theora herda build-type vazio (sem target_compile_options) => SMOKING GUN do menu (libtheora -O0). Se seta -O => hipotese 1 refutada pro codec => migra p/ nucleo/tempo.
- Veredito por tree: ver secao 5 acima e relatorio dlgfix2_theora_target_probe.txt.
- Cap mantido: depois de flags (+corrigir se for o caso) e re-medir [THEORAPROBE], PARA o menu e volta p/ iluminacao dinamica em interiores (bloqueador real de jogabilidade).
- Relatorio: dlgfix2_theora_target_probe.txt. Nenhum source alterado, nenhum checkout/build/commit/push/merge.

## Bloco CMAKE-O2-DRYRUN-CONTORNA-ELO7 (20261230_135058)

- Foco: menu 60 fps. Smoking gun do menu (libtheora -O0) tem UM elo nao-lido: (7) toolchain NDK nao popula flags p/ nome custom. E comportamento conhecido do NDK (baixa probabilidade de quebrar), mas nao li o arquivo (fora do repo).
- PATCH PROPOSTO (dry-run em dlgfix2_cmake_o2_releasegold.diff): set(CMAKE_C_FLAGS_RELEASEMASTERGOLD "-O2") + CXX, no XRay.Compiler.GNULike.cmake, apos o bloco Debug -Og e ANTES do include(android/Dependencies). Isso IMPOE -O2 por-config, CONTORNANDO o elo 7: se o toolchain deixou vazio, o set preenche; se injetou algo, o set sobrescreve p/ -O2. Em ambos os casos libtheora compila -O2. NAO ha cenario em que o patch prejudique.
- Por isso NAO precisamos de job so de compile_commands (opcao B) antes de editar: o patch torna a confirmacao previa redundante, e o re-measure [THEORAPROBE] no build de correcao da o ground-truth de graca (se upd cair => hipotese 1 certa; se nao cair => refutada com dado, migra p/ nucleo/tempo). 1 ciclo confirma OU corrige.
- -O2 vs -O3: default -O2 (seguro, padrao release; libtheora C puro). -O3 e variante de 1 token se quiser arriscar mais vetorizacao (geralmente ok p/ C puro, mas -O2 ja deve trazer a ordem de grandeza que falta).
- Proximo: autorizacao ('aplica') => backup .bak + apply + SHA match + commit diag + push => build Android => rodar COM flag (touch /sdcard/XRay/theora_probe_unfreeze.flag) => coletor [THEORAPROBE] => se upd cair p/ ~2-4 ms, menu anima em 60 sem congelar (congelado D vira so fallback); se nao cair, refuta hipotese 1 e migra p/ dry-run do split interno de Decode (sched_getcpu + ReadData/ogg_packetout/theora_packetin/theora_YUVout).
- Cap mantido: depois de flags + re-medir, PARA o menu e volta p/ iluminacao dinamica em interiores (bloqueador real de jogabilidade).
- Nenhum source alterado, nenhum commit/push/build/merge neste bloco (dry-run).

## Bloco CMAKE-O2-DRYRUN-V2-ASCII-FIX (20261230_135752)

- Foco: menu 60 fps. CORRECAO DE ENCODING: o dry-run v1 inseriu 独立 (caractere chines) no comentario do CMake. Artefato de IME meu. Bloqueia apply (nao pode ir lixo no codigo-fonte). V2 corrige para "independente" (ASCII puro) e adiciona coerencia is_ascii no bloco inserido.
- CORRECAO DE AWK: o veredito do v1 quebrou com unterminated string (aspas simples dentro de string dupla no print). Consertado no v2.
- Terceiro typo meu nesta esteira (walrus v3b, coerc_ v1, 独立+awk v2). Assumido.
- Patch inalterado em essencia: set(CMAKE_C_FLAGS_RELEASEMASTERGOLD "-O2") + CXX, no GNULike, apos bloco Debug -Og e ANTES do include(android/Dependencies). Contorna elo 7 (toolchain NDK). NAO ha cenario em que prejudique.
- Instrucao do usuario aceita: tarefas pesadas (split interno de Decode, ler toolchain NDK fora do repo, compile_commands no CI) vao pro Opencode. Patch de CMake e leve (1 arquivo, 10 linhas) => fica aqui.
- Proximo: se sair TUDO_OK (6 coerencias, incluindo ascii) + diff ASCII puro, responda APLICA.
- Nenhum source alterado, nenhum commit/push/build/merge neste bloco (dry-run).

## Bloco CMAKE-O2-APPLIED (20261230_150410)

- Foco: menu 60 fps. CMAKE-O2 APLICADO na branch diag (commit 5afae9858).
- Mudanca: force -O2 para CMAKE_C_FLAGS_RELEASEMASTERGOLD e CMAKE_CXX_FLAGS_RELEASEMASTERGOLD em cmake/XRay.Compiler.GNULike.cmake, apos bloco Debug -Og e antes de include(android/Dependencies).
- Objetivo: evitar que deps FetchContent, especialmente libtheora, caiam em -O0 por build-type custom nao reconhecido pelo toolchain NDK.
- Validacao antes do commit: ancora unica; 6 coerencias OK incluindo ASCII puro; diff aplicado == dlgfix2_cmake_o2_releasegold_v2.diff byte-a-byte + SHA256 match; staged == exatamente cmake/XRay.Compiler.GNULike.cmake.
- Backup: cmake/XRay.Compiler.GNULike.cmake.bak_cmake_o2_20261230_150410.
- Proximo: disparar Android na branch diag pelo browser (Actions -> Android -> Run workflow -> diag/dlgms-menu60-20261228_124931). Apos build verde: rodar app COM flag (touch /sdcard/XRay/theora_probe_unfreeze.flag), navegar menu animado ~10s, fechar, coletar [THEORAPROBE].
- Decisao por dado: se upd cair para ~2-4 ms, hipotese flags confirmada e menu pode animar em 60 sem congelar. Se nao cair, hipotese flags refutada e proximo passo pesado vai para Opencode: split interno de Decode + sched_getcpu + possivel compile_commands.
- Cap mantido: depois de flags + re-medir, PARA o menu e volta para iluminacao dinamica em interiores.

## Bloco THEORAPROBE-COLLECT-232-COMPARE (20261230_163723)

- Foco: menu 60 fps. Build #232 (commit 5afae9858) com CMAKE-O2 aplicado.
- Coletor comparou sessao nova (5afae9858) contra sessao antiga (e825c4ce2), agregando [THEORAPROBE] ctx=menu.
- Decisao por dado: reducao de upd define se flags era gargalo, parcial, ou refutado.

=== SESSOES ===
old_commit=e825c4ce2 old_rows=113 old_menu=113
new_commit=5afae9858 new_rows=109 new_menu=109 new_other=0

=== FLAG STATUS ===
>>> FLAG_ON: new_ctx_menu=109 (>=10). Temos custo ANIMADO do build #232.

=== AGREGADO NOVO ctx=menu (#232, CMAKE-O2) ===
  upd        mean=3.383 med=1.880 p95=9.970 mn=0.206 mx=12.811 n=109  (73.4% do tot)
  alloc      mean=0.055 med=0.002 p95=0.129 mn=0.000 mx=0.647 n=109  (1.2% do tot)
  dec        mean=0.763 med=0.532 p95=1.621 mn=0.208 mx=3.268 n=109  (16.6% do tot)
  glerr_pre  mean=0.008 med=0.007 p95=0.016 mn=0.003 mx=0.021 n=109  (0.2% do tot)
  up         mean=0.399 med=0.257 p95=0.756 mn=0.116 mx=3.411 n=109  (8.7% do tot)
  glerr_post mean=0.002 med=0.002 p95=0.005 mn=0.000 mx=0.006 n=109  (0.0% do tot)
  TOT        mean=4.611 med=3.156 p95=12.262 mn=0.534 mx=15.458 n=109

=== COMPARACAO #231 -> #232 (ctx=menu) ===
  bloco        old_mean   new_mean      delta  reducao
  upd            14.500      3.383    -11.117    76.7%
  alloc           2.446      0.055     -2.391    97.8%
  dec             2.034      0.763     -1.270    62.5%
  glerr_pre       0.008      0.008     +0.000    -0.6%
  up              0.478      0.399     -0.079    16.5%
  glerr_post      0.002      0.002     -0.000     1.8%
  tot            19.468      4.611    -14.857    76.3%

=== VEREDITO COMPARATIVO ===
upd_old=14.500 upd_new=3.383 reducao=76.7%
tot_new=4.611 vs teto_60fps=16.67

=> DA_PRA_ANIMAR_EM_60: novo tot_mean=4.611 <= 16.67.

=> FLAGS_FORTE: upd caiu 76.7%. Hipotese libtheora -O0 fortemente confirmada.
   Proximo: se tot_new <= 16.67, remover congelamento como caminho principal e manter PATCH 2 v3b apenas como fallback opcional.
   Se tot_new > 16.67, atacar o restante do budget (alloc/dec/up) ou thread, mas ja com causa raiz parcial provada.

=== POR TEXTURA NOVO ctx=menu ===
  ui\video_voroni_crop (432x160) n=50 tot_mean=1.348 dominante=upd
      upd        mean=0.702 (52.1%)
      alloc      mean=0.004 (0.3%)
      dec        mean=0.438 (32.5%)
      glerr_pre  mean=0.005 (0.4%)
      up         mean=0.198 (14.7%)
      glerr_post mean=0.001 (0.1%)
  ui\video_water_crop (576x416) n=49 tot_mean=8.568 dominante=upd
      upd        mean=6.591 (76.9%)
      alloc      mean=0.117 (1.4%)
      dec        mean=1.190 (13.9%)
      glerr_pre  mean=0.012 (0.1%)
      up         mean=0.655 (7.6%)
      glerr_post mean=0.003 (0.0%)
  ui\video_window (336x176) n=10 tot_mean=1.536 dominante=upd
      upd        mean=1.076 (70.1%)
      alloc      mean=0.001 (0.1%)
      dec        mean=0.300 (19.5%)
      glerr_pre  mean=0.004 (0.3%)
      up         mean=0.154 (10.0%)
      glerr_post mean=0.001 (0.1%)

- Relatorio: dlgfix2_theoraprobe_collect_232_compare.txt
- Nenhum source alterado, nenhum commit/push/build/merge neste bloco (read-only).

## Bloco CLEAN-MENU-ANIMATED-DRYRUN-POS-232 (20261230_165956)

- Foco: menu 60 fps. Build #232 (commit 5afae9858, CMAKE-O2) confirmou hipotese com dado forte:
  - upd: 14.500 -> 3.383 ms (-76.7%)
  - tot: 19.468 -> 4.611 ms (-76.3%)
  - tot_new <= 16.67 => DA_PRA_ANIMAR_EM_60
  - FLAGS_FORTE: libtheora -O0 era gargalo principal.
- Observacao de risco residual: p95=12.262 ms, max=15.458 ms so Theora. Medio folga, pico perto do budget. Precisa validar FPS no build limpo.
- Proximo passo: patch limpo CLEAN-MENU-ANIMATED. Dry-run salvo em dlgfix2_clean_menu_animated.diff.
  - reverte THEORAPROBE;
  - remove PATCH 2 v3b freeze;
  - restaura caminho normal Update/DecompressFrame/glTexSubImage2D;
  - remove extern g_ui_menu_active somente se ficar sem uso no cpp;
  - mantem CMAKE-O2.
- Depois do apply/build: menu deve animar sem flag. Teste: remover flag, instalar APK, abrir menu, verificar FPSMETER e estabilidade.
- Cap mantido: apos validar menu animado, PARA o menu e volta para iluminacao dinamica em interiores.
- Nenhum source alterado, nenhum commit/push/build/merge neste bloco (dry-run).

## Bloco CLEAN-MENU-ANIMATED-APPLIED (20261230_174017)

- Foco: menu 60 fps. CLEAN-MENU-ANIMATED APLICADO na branch diag (commit ac349640a).
- Mudanca: reverte THEORAPROBE e remove PATCH 2 v3b freeze em src/Layers/xrRenderGL/glSH_Texture.cpp. Mantem CMAKE-O2 em cmake/XRay.Compiler.GNULike.cmake.
- Objetivo: menu Theora animado por padrao, sem flag, usando caminho nativo restaurado.
- Validacao antes do commit: probe presente; reverse unico; freeze removido; extern removido se sem uso; residuos=0; ASCII puro; diff aplicado == dlgfix2_clean_menu_animated.diff byte-a-byte + SHA256 match; staged == exatamente glSH_Texture.cpp.
- Backup: src/Layers/xrRenderGL/glSH_Texture.cpp.bak_clean_menu_20261230_174017.
- Residio nao bloqueante: header ainda pode declarar m_theora_menu_frozen. Isso pode gerar warning, mas nao deve quebrar com -Werror off. Higiene futura: micro-probe do header e remocao do membro se existir.
- Proximo: disparar Android na branch diag pelo browser. Apos build verde: instalar APK, remover flag opcionalmente, abrir menu e verificar se anima em ~60 fps sem congelar.
- Decisao por dado previa (#232): upd medio 3.383 ms, tot medio 4.611 ms, p95 12.262 ms, max 15.458 ms. Medio cabe folgado; pico perto do budget. Precisa validar FPS real.
- Cap mantido: apos validar menu animado, PARA o menu e volta para iluminacao dinamica em interiores.

## Bloco VIDEODIAG-PROBE-POS-233 (20261230_201233)

- Foco: menu 60 fps. Build #233/ac349640a confirmado no log: THEORAPROBE=0.
- Pendencia descoberta pelo sanity: VIDEODIAG=384 ainda presentes, incluindo GPU readback center. Isso nao e o probe removido, mas pode ser diagnostico antigo ativo.
- Este bloco: probe read-only para localizar fontes de [VIDEODIAG], verificar gating por -video_diag, procurar glReadPixels/glGetTexImage/readback, analisar progressao Theora e candidatos de FPS no log.
- Decisao: se GPU readback for incondicional ou caro, proximo passo eh dry-run para gate/remocao diagnostico. Se for apenas periodico e o menu estiver 60 fps, limpar depois como higiene e seguir para iluminacao dinamica em interiores.
- Nenhum source alterado, nenhum commit/push/build/merge neste bloco (read-only).

## Bloco REMOVE-VIDEODIAG-READBACK-DRYRUN (20261230_202634)

- Foco: menu 60 fps. Build ac349640a confirmado: THEORAPROBE=0 e FPSMETER/PHASEMS ja mostram menu nativo animado em ~60 fps na maior parte das janelas (total_ms frequentemente 6-11 ms).
- Pendencia: VIDEODIAG ainda ativo nao por -video_diag, mas por log_this_frame baseado em s_upload_count % 30. Isso dispara FBO + glReadPixels + diagnostics periodicamente, com potencial stall GPU e spikes (ex.: frame 1713 avg_fps=21.91, total_ms=35.86).
- Este bloco: dry-run read-only para remover o bloco caro de GPU readback/telemetry/first-frame diag em glSH_Texture.cpp, mantendo CHK_GL(glTexSubImage2D...).
- Proximo: se sair TUDO_OK_REMOVE_VIDEODIAG_READBACK, autorizar apply cirurgico, commit/push, build #234, testar menu sem flag e confirmar ausencia de spikes.
- Cap mantido: apos validar menu animado limpo, PARA o menu e volta para iluminacao dinamica em interiores.
- Nenhum source alterado, nenhum commit/push/build/merge neste bloco (dry-run).

## Bloco REMOVE-VIDEODIAG-READBACK-DRYRUN-V8 (20261230_220616)

- Foco: menu 60 fps. v6/v7 abortaram com seguranca por whitelist positiva linha a linha: GLuint fbo = 0; e GLint swz[4]={0,0,0,0}; GLint mnf=0, mgf=0; sao declaracoes do bloco diagnostico FBO/readback/DBG-P2, nao codigo essencial.
- v8 muda a validacao: em vez de whitelistar cada OTHER, usa rede de seguranca negativa no tail [err_after, closing). O tail so pode ser removido se nao contiver FORBIDDEN_TAIL essencial pos-upload, contiver DIAG_EVIDENCE, e tiver ESS puro = 0.
- FORBIDDEN_TAIL inclui Update, DecompressFrame, frame.resize, glTexSubImage2D, frame.data(), swap essencial, return;, glBindTexture(desc, format = GL_RGBA/BGRA, w/h, frame vector, pos, etc.
- Estrategia de remocao: tail inteiro pos-upload + linhas diag pre-upload unicas. CHK_GL(glTexSubImage2D(... frame.data() ...)) preservado.
- Pos-validacoes: sobrevivencia do essencial, residuos=0, prefixo/sufixo fora da funcao identicos, ASCII puro.
- Proximo: se sair TUDO_OK_REMOVE_VIDEODIAG_READBACK_V8, autorizar apply cirurgico (backup .bak + SHA match diff v8 + staged so glSH_Texture.cpp + commit + push), build #234, testar menu SEM flag, confirmar ausencia de spikes (frame 1713 avg_fps=21.91 deve sumir).
- Cap mantido: apos validar menu animado limpo, PARA o menu e volta para iluminacao dinamica em interiores.
- Nenhum source alterado, nenhum commit/push/build/merge neste bloco (dry-run).

## Bloco REMOVE-VIDEODIAG-READBACK-V8-APPLIED (20261230_220909)

- Foco: menu 60 fps. REMOVE-VIDEODIAG-READBACK v8 APLICADO na branch diag (commit e84cb8b45).
- Mudanca: remove tail pos-upload inteiro [err_after, closing) + 6 linhas diag pre-upload em CTexture::apply_theora. Remove FBO readback periodico, telemetry, upload gate, first-frame diag, DBG-P2, VIDEODIAG. Mantem CHK_GL(glTexSubImage2D(... frame.data() ...)), swap essencial, Update/DecompressFrame/resize.
- Objetivo: eliminar stall de GPU readback a cada 30 uploads que causava spikes (frame 1713 avg_fps=21.91, total_ms=35.86).
- Validacao antes do commit: ESS=0 no tail, FORBIDDEN_TAIL ausente, DIAG_EVIDENCE presente, sobrevivencia do essencial, residuos=0, prefixo/sufixo fora da funcao identicos, ASCII puro, diff aplicado == dlgfix2_remove_videodiag_readback_v8.diff byte-a-byte + SHA256 match, staged == exatamente glSH_Texture.cpp.
- Backup: src/Layers/xrRenderGL/glSH_Texture.cpp.bak_v8_20261230_220909.
- Proximo: disparar Android na branch diag pelo browser. Apos build verde: instalar APK, remover flag antigo (rm -f /sdcard/XRay/theora_probe_unfreeze.flag), abrir menu SEM flag, observar FPS/estabilidade por 20-30s. Esperado: menu animando sem spikes de readback.
- Cap mantido: apos validar menu animado limpo, PARA o menu e volta para iluminacao dinamica em interiores.

## Bloco SANITY-234-READBACK-OFF (20261230_224554)

- Foco: menu 60 fps. Build #234/e84cb8b45 com REMOVE-VIDEODIAG-READBACK aplicado.
- Coletor read-only isolou sessao commit[e84cb8b45] e contou diagnosticos.
- Criticos esperados: THEORAPROBE=0, GPU_readback=0, Theora_upload=0.
- VIDEODIAG residual pode existir de outras fontes (Decode/Load/Present), mas o bloco caro de FBO readback em apply_theora deve sumir.
- Decisao: se sanity OK e observacao visual confirmar menu animado sem spike, PARA o menu e volta para iluminacao dinamica em interiores.
- Se sanity mostrar readback/upload !=0, confirmar APK e84cb8b45.
- Se readback/upload=0 mas FPS/PHASEMS ainda tiver spike, proximo pesado vai para Opencode: perfil mais fino / thread / analise de dorender_ms fora do Theora.
- Nenhum source alterado, nenhum commit/push/build/merge neste bloco (read-only).

## Bloco MENU-234-FINAL-VALIDACAO-OPERACIONAL (20261230_225253)

- Foco: menu 60 fps. Build final do menu: e84cb8b45.
- Confirmado por log: THEORAPROBE=0, GPU_readback=0, Theora_upload=0.
- Diagnostico caro de FBO/readback em apply_theora foi removido com seguranca.
- FPS apos warmup: mean=%.2f min=%.2f max=%.2f below40=%d.
- PHASEMS apos warmup: mean=%.3f p95=%.3f max=%.3f.
- Observacao do usuario: menu esta bem fluido, sem percepcao de travamento.
- Decisao: MENU VALIDADO OPERACIONALMENTE. Nao caçar spikes residuais agora.
- Pendencia nao bloqueante: VIDEODIAG residual de Decode/Load/Present permanece, mas nao e o readback caro de apply_theora.
- Cap cumprido: parar o menu e voltar para iluminacao dinamica em interiores.
- Proximo bloco: mapeamento read-only da iluminacao dinamica em interiores, antes de qualquer patch.
- Nenhum source alterado, nenhum commit/push/build/merge neste bloco (read-only).

## Bloco INTERIOR-LIGHTING-MAP-READONLY (20261231_203304)

- Foco novo: iluminacao dinamica em interiores.
- Restricao dura registrada: nao usar loading completo de 30 minutos como loop de teste.
- Este bloco: mapeamento read-only no repo para localizar pipelines de luz, textura, shader, level/material, cache/launcher e Android GLES.
- Objetivo do mapa: decidir entre (a) conversao offline de texturas, (b) cache/warm shader por dispositivo, (c) micro-cena/debug level, (d) save dourado, ou combinacao.
- Nenhum source alterado, nenhum commit/push/build/merge neste bloco (read-only).
- Relatorio: dlgfix2_interior_lighting_map.txt

## Bloco LIGHTDIAG-COLOR-OUTLIER-MINE (20261231_221845)

- Foco: iluminacao dinamica em interiores.
- Mining read-only dos logs antigos com [LIGHTDIAG].
- total_lightdiag_lines=2800
- outlier_lines=10
- Achado inicial: stats de cor mostraram max=255.00, sugestao forte de unidade errada (0-255 vs 0-1) ou artefato de log.
- Hipotese estreita: algumas luzes dinamicas podem estar sendo registradas/entregues com cor fora da faixa normal 0..1.
- Proximo passo: inspecionar log_light_diag.h e call sites para saber se o color logado e o valor real enviado ao shader ou apenas formatacao do hook.
- Nenhum source alterado, nenhum build/commit/push.

## Bloco LIGHTDIAG-255-FORENSICS (20261231_222625)

- Foco: iluminacao dinamica em interiores.
- Achado: 10 linhas [LIGHTDIAG] com color=(255,255,255), mesma luz point type=1 pos=(156.18,-6.53,190.22) range=5 shadow=0 frames 1127-1162.
- Leitura: anomalia concreta, mas pequena. Pode ser valor real fora de faixa 0..1 ou artefato do hook. Proximo: forensics read-only do log e codigo.
- Nenhum source alterado, nenhum build/commit/push.

## Bloco LIGHT-COLOR-TYPE-PROBE (20261231_224337)

- Foco: iluminacao dinamica em interiores / anomalias visiveis invisiveis.
- Achado anterior: [LIGHTDIAG] loga diretamente L->color.r/g/b. O valor 255 nao e formatacao do hook.
- Pergunta unica agora: L->color e float 0..1 ou byte/DWORD 0..255?
- Se float: 255 e valor real suspeito e precisa rastrear atribuicao.
- Se byte/DWORD: 255 pode ser artefato de representacao de cor branca; encerrar linha e voltar ao foco de interiores.
- Nenhum source alterado, nenhum build/commit/push.

## Bloco INTERIOR-LIGHT-VISUAL-EVIDENCE-PROBE (20261231_225739)

- Foco: iluminacao dinamica em interiores.
- Evidencia visual nova: prints mostram lampadas/tubulares acesas como objetos emissive, mas sem iluminar paredes/chao/NPCs.
- Ha cortes diagonais/pretos suspeitos, sugerindo stencil/scissor/light volume mascarado ou invertido.
- Achado anterior confirmado: Fcolor e float; color=(255,255,255) no LIGHTDIAG e valor real, nao artefato de byte.
-correcao: MUZZLELIGHT3 esta em accum_point e nao prova muzzle/arma; e debug de point light.
- Hipoteses principais: H1 stencil/scissor mascarando luz; H2 shader de acumulacao errado no GLES; H3 cor/intensidade em unidade errada; H4 luz interior tratada como emissive-only/static; H5 material/textura contribuindo.
- Proximo: probe read-only de accum_point, enable_scissor/dbt, r2_R_lights, Fcolor e tags de log atuais.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco NO-STENCIL-SCISSOR-PROBE (20261231_230118)

- Foco: iluminacao dinamica em interiores.
- Evidencia visual: lampadas/tubulares acesas como emissive, mas sem iluminar superficies; cortes diagonais suspeitos.
- Suspeito estrutural forte: command line antiga mostra (no_stencil), enquanto accum_point usa stencil/Carmack reverse para light volume.
- Log atual tem LIGHTDIAG=0; provavel ausencia de /sdcard/XRay/render_diag.txt e/ou log ser de menu, nao da sessao dos prints.
- color=(255,255,255) continua anomalia real porque Fcolor e float, mas agora nao e necessariamente a causa principal da escuridao.
- Proximo: probe read-only de no_stencil/bStencil/GL_STENCIL/set_Stencil/enable_scissor/accum_point/shader refs.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco NO-STENCIL-EXACT-PROBE (20261231_230406)

- Foco: iluminacao dinamica em interiores.
- Correcao: render_diag.txt existe, então LIGHTDIAG está habilitado; log atual não tem LIGHTDIAG porque parece ser menu/boot-only, sem level carregado.
- Suspeito principal elevado: command line atual tem (no_stencil), e accum_point usa stencil/Carmack reverse para light volume.
- Backend GL tem gate no_stencil que pode glDisable(GL_STENCIL_TEST).
- color=(255,255,255) continua anomalia real, mas secundária frente à possível ausência de acumulação dinâmica por stencil.
- Proximo: probe read-only do código exato de set_Stencil/no_stencil, origem da flag, user_android_display.ltx e Core.Params.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco STENCIL-ORIGIN-CONTEXT-PROBE (20261231_231025)

- Foco: iluminacao dinamica em interiores.
- Estado: log atual e menu/boot-only; render_diag.txt existe; LIGHTDIAG=0 porque nao houve level carregado.
- Achado forte: backend GL tem gate no_stencil que, se Core.Params contiver -no_stencil, transforma set_Stencil(TRUE) em glDisable(GL_STENCIL_TEST).
- Nuance critica: log mostra (no_stencil), mas codigo procura -no_stencil. Preciso descobrir string real e origem.
- Segundo suspeito: glHW.cpp tem attributes.stencil=false em algum caminho; android_gles_renderer.cpp tem SDL_GL_STENCIL_SIZE=8 em outro. Preciso descobrir contexto ativo.
- Hipotese principal: light volume dinamico depende de stencil, mas stencil esta desligado/indisponivel no Android/GLES.
- color=(255,255,255) permanece anomalia real secundaria; nao misturar com stencil agora.
- Proximo: probe read-only de origem da flag, command line exata, entry_point/android params, contexto GL stencil e r2 no_stencil usage.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco STENCIL-CONTEXT-EXACT-PROBE (20261231_231641)

- Foco: iluminacao dinamica em interiores.
- Correcao decisiva dada pelo usuario: parametros entre parenteses no command line indicam opcao DESATIVADA. Portanto (no_stencil) nao ativa o gate -no_stencil.
- Hipotese H_flag_no_stencil morta para esta sessao: Core.Params nao contem -no_stencil literal.
- Nova hipotese principal: contexto/framebuffer GL pode estar sem stencil buffer util, mesmo sem flag, quebrando accum_point/accum_spot via Carmack reverse.
- Conflito no codigo: glHWCaps.cpp declara bStencil=TRUE, mas glHW.cpp tem attributes.stencil=false em algum caminho; android_gles_renderer.cpp tem SDL_GL_STENCIL_SIZE=8 em outro.
- Pergunta unica: qual caminho de criacao de contexto GL esta ativo no APK atual e se ele pede/obtém stencil buffer.
- color=(255,255,255) permanece anomalia real secundaria; nao misturar com stencil agora.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco ACTIVE-GL-CONTEXT-PROBE (20261231_232158)

- Foco: iluminacao dinamica em interiores.
- Correcao decisiva do usuario: (no_stencil) no command line significa opcao DESATIVADA. Portanto H_flag_no_stencil esta morta para esta sessao.
- attributes.stencil=false aparece em caminho Emscripten/WebGL, provavelmente nao ativo no Android. Precisa confirmar ifdef.
- SDL_GL_STENCIL_SIZE=8 aparece em glHW.cpp e android_gles_renderer.cpp. Precisa descobrir qual cria o contexto real ativo.
- entry_point Android usa render_gl::GetRendererModule(); android_gles_renderer.cpp tem cara de stub ([GLES-STUB]).
- Nova hipotese principal: contexto/framebuffer ativo pode nao ter stencil buffer util, ou stencil esta sendo perdido/inviabilizado em render target, mesmo sem flag.
- color=(255,255,255) permanece anomalia real secundaria; nao misturar com stencil agora.
- Proximo: probe read-only do contexto GL ativo, ifdef Web vs Android, gate do STENCILDIAG e glHWCaps.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco GLHW-CONTEXT-ORDER-PROBE (20261231_232641)

- Foco: iluminacao dinamica em interiores.
- Estado: H_flag_no_stencil morta; (no_stencil) no command line significa desativado.
- Estado: attributes.stencil=false e caminho Web/Emscripten, provavelmente irrelevante para Android.
- Estado: android_gles_renderer.cpp parece stub; entry_point Android usa render_gl.
- Novo suspeito principal: glHW.cpp pode criar contexto SDL antes de setar SDL_GL_STENCIL_SIZE=8.
- Se confirmado, isso explicaria stencil ausente/inutil sem GL error, quebrando light volume/Carmack reverse.
- STENCILDIAG existe e usa render_diag.txt; render_diag.txt existe; log atual menu-only nao teve cena 3D suficiente.
- Proximo: probe read-only da ordem exata SDL_GL_SetAttribute/CreateContext em glHW.cpp e defines de plataforma.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco CTX-ORDER-DLIGHT-PROBE (20261231_232910)

- Foco: iluminacao dinamica em interiores.
- Estado anterior: (no_stencil) desativado; caminho Web attributes.stencil=false irrelevante para Android; android_gles_renderer parece stub; render_gl/glHW.cpp e o caminho provavel.
- Pergunta P1: SetPrimaryAttributes() com SDL_GL_STENCIL_SIZE=8 e chamado antes de SDL_GL_CreateContext()?
- Pergunta P2: r2_allow_r1_lights off / r1_dlights on desligam accumulation de point/spot lights no R2/GL?
- Novo suspeito config: r2_allow_r1_lights off pode impedir luzes dinamicas R1 de serem usadas pelo renderer R2.
- color=(255,255,255) permanece anomalia secundaria; nao misturar agora.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco R1LIGHTS-CTX-ORDER-PROBE (20261231_233228)

- Foco: iluminacao dinamica em interiores.
- Estado anterior: (no_stencil) desativado; caminho Web attributes.stencil=false irrelevante; android_gles_renderer parece stub; render_gl/glHW.cpp e caminho provavel.
- Suspeito forte novo: user_android_display.ltx tem r1_dlights on e r2_allow_r1_lights off.
- Pergunta P1: SetPrimaryAttributes(), que pede SDL_GL_STENCIL_SIZE=8, e chamado antes de SDL_CreateWindow/SDL_GL_CreateContext?
- Pergunta P2: R2FLAG_R1LIGHTS / r2_allow_r1_lights bloqueia accum_point/accum_spot no renderer R2/GL?
- Se P2 for verdadeira, causa provavel e config/pipeline: luzes dinamicas R1 existem mas sao ignoradas pelo R2.
- Se P1 for ruim, causa provavel e contexto GL sem stencil por ordem errada de SDL_GL_SetAttribute/CreateContext.
- color=(255,255,255) permanece anomalia secundaria; nao misturar agora.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco R1LIGHTS-USAGE-OBTAIN-PROBE (20261231_233919)

- Foco: iluminacao dinamica em interiores.
- Estado anterior: r2_allow_r1_lights off nao aparece bloqueando diretamente accum_point/accum_spot em r2_R_lights.cpp.
- Estado anterior: ObtainRequiredWindowFlags e chamado antes de SDL_CreateWindow; falta confirmar se chama SetPrimaryAttributes.
- Pergunta P1: ObtainRequiredWindowFlags do render_gl chama SetPrimaryAttributes()?
- Pergunta P2: R2FLAG_R1LIGHTS e usado efetivamente em algum lugar ou e flag morta/legada?
- Pergunta P3: Onde LP.v_point / LP.v_spot sao populados e sob quais condicoes?
- Se P1 for OK e P2 for morta, stencil/config saem do centro e foco vira coleta/visibilidade/shader/uniform/material.
- color=(255,255,255) permanece anomalia secundaria; nao misturar agora.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco LIGHTDB-STATIC-PROBE (20261231_234211)

- Foco: iluminacao dinamica em interiores.
- Achado novo: R2FLAG_R1LIGHTS e usado em Light_DB.cpp: if (L->flags.bStatic && !ps_r2_ls_flags.test(R2FLAG_R1LIGHTS)) return; Isso pode descartar luzes estaticas antes de Export(package).
- Isso explica melhor os prints: lampadas/tubulares visíveis como objeto/emissive, mas sem iluminar superficies.
- Contexto/stencil: D3DXRenderBase::ObtainRequiredWindowFlags chama HW.SetPrimaryAttributes; se render_gl usa essa base, SDL_GL_STENCIL_SIZE=8 e pedido antes de SDL_CreateWindow. Hipotese de ordem errada enfraquece.
- Proximo: probe read-only de Light_DB.cpp completo, bStatic, L_Dynamic/Export, heranca render_gl e ltx.
- color=(255,255,255) permanece anomalia secundaria; nao misturar agora.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco BSTATIC-OWNER-PROBE (20261231_234813)

- Foco: iluminacao dinamica em interiores.
- Achado decisivo: CLight_DB::add_light descarta luzes estaticas se R2FLAG_R1LIGHTS estiver off: if (L->flags.bStatic && !ps_r2_ls_flags.test(R2FLAG_R1LIGHTS)) return; antes de L->Export(package).
- Config atual: user_android_display.ltx tem r2_allow_r1_lights off.
- Hipotese principal: lampadas/tubulares de interiores sao luzes estaticas de mapa e estao sendo ignoradas pelo renderer.
- Pendencia: confirmar quem seta bStatic=true e se os objetos dos prints caem nesse caminho.
- Ruído observado: ha possivel linha duplicada/mal indentada de LightDiag::LogLightStatic em add_light.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco BSTATIC-ORIGIN-CONFIRM (20261231_235054)

- Foco: iluminacao dinamica em interiores.
- Gate confirmado: CLight_DB::add_light descarta luzes estaticas se R2FLAG_R1LIGHTS off.
- Pendencia: confirmar origem de bStatic=true em Light_DB.cpp linhas 30 e 112.
- Se bStatic=true vier de luzes estaticas de mapa/interiores, r2_allow_r1_lights off e causa provavel da escuridao visual sem erro GL.
- LightDiag D0 usa enable_lightdiag.txt e lightdiag_d0.txt; diferente do [LIGHTDIAG] do engine log que usa render_diag.txt.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco STATIC-LIGHT-CONSUMPTION-PROBE (20261231_235846)

- Foco: iluminacao dinamica em interiores.
- Candidato forte: luzes estaticas de mapa/interiores sao criadas com bStatic=true em Light_DB::Load e LoadHemi.
- Gate: add_light descarta bStatic se R2FLAG_R1LIGHTS off, antes de Export(package).
- Config atual: r2_allow_r1_lights off.
- Isso explica prints: lampadas/tubulares visiveis como emissive, mas sem iluminar superficies; sem erro GL; global.
- Pendencia read-only: confirmar consumo de v_static/v_hemi, save do ltx e override por command line/console.
- color=(255,255,255) permanece anomalia secundaria; nao misturar agora.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco STATIC-LIGHT-CHAIN-FINAL-PROBE (20270101_000726)

- Foco: iluminacao dinamica em interiores.
- Estado: confirmado que luzes estaticas sao criadas com bStatic=true e guardadas em v_static/v_hemi.
- Estado: confirmado gate em add_light: bStatic + R2FLAG_R1LIGHTS off => return antes de Export(package).
- Estado: config atual tem r2_allow_r1_lights off.
- Lacuna: ainda nao visto quem consome v_static/v_hemi e se elas passam por add_light/Export/package.
- Se v_static/v_hemi forem consumidas por add_light, causa provavel e r2_allow_r1_lights off.
- Se v_static/v_hemi nunca forem consumidas, causa provavel e luz estatica carregada mas nunca exportada para o renderer.
- Proximo: probe read-only final da corrente: Light_DB completo, repo-wide v_static/v_hemi, package/add_light/spatial, config save/override.
- color=(255,255,255) permanece anomalia secundaria; nao misturar agora.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco STATIC-LIGHT-SPATIAL-INSERTION-PROBE (20270101_001852)

- Foco: iluminacao dinamica em interiores.
- Achado forte: v_static/v_hemi sao populados em Light_DB::Load/LoadHemi, mas repo-wide so aparecem em reserve/push_back/clear.
- Isso sugere luz estatica carregada mas nunca consumida/exportada/inserida no renderer.
- add_light e chamado por caminhos espaciais (r2_R_calculate / r__dsgraph_build), nao por loops em v_static/v_hemi.
- r2_allow_r1_lights off ainda pode ser gate condicional, mas so importa se a luz chegar a add_light.
- Proximo: probe read-only de insercao espacial/export de luzes estaticas, Light_Package, light.cpp, r2_R_calculate, r__dsgraph_build e git history curto.
- color=(255,255,255) permanece anomalia secundaria; nao misturar agora.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco STATIC-LIGHT-INSERT-ARCHAEOLOGY (20270101_002400)

- Foco: iluminacao dinamica em interiores.
- Confirmado: v_static/v_hemi sao storage morto (so reserve/push_back/clear). Update() nunca os itera.
- Confirmado: add_light so e alimentado por queries espaciais STYPE_LIGHTSOURCE; luzes estaticas nunca sao inseridas no SpatialSpace.
- Reordenacao: r2_allow_r1_lights off e gate CONDICIONAL e secundario; a luz nem chega em add_light. Testar config agora seria chute.
- Nuance: point lights de Load tem tipo certo (default STYPE_LIGHTSOURCE) mas faltam insert; hemi lights tem tipo HEMI e consumidor propio (LightTrack), mapear separado.
- Pergunta unica: onde o engine original inseria luzes estaticas no SpatialSpace e esse insert foi perdido na portabilidade?
- Proximo: arqueologia read-only (git log -S insert_this/SpatialSpace/add_light/v_static/v_hemi; padrao de insert de outras luzes; quem chama Lights.Load/LoadHemi; procurar AddToScene/Register/ExportAll).
- color=(255,255,255) permanece anomalia secundaria; nao misturar agora.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco LINCHPIN-SETACTIVE-TWO-WORLDS (20270101_004225)

- Foco: iluminacao dinamica em interiores.
- CORRECAO HONESTA: a hipotese "storage morto" NAO esta confirmada. Depende do linchpin light::set_active(true).
- Mundo 1 (set_active INSERE no spatial): luz estatica chega em add_light; gate r2_allow_r1_lights off a mata antes do Export. Causa = CONFIG. Teste barato (ltx, sem rebuild) vale.
- Mundo 2 (set_active NAO insere): luz estatica fica so em v_static/v_hemi; q_sphere nunca a ve; add_light nunca roda; gate nem e alcancado. Causa = CODIGO (insert/export perdido). Mudar config nao adianta.
- Ambos os mundos produzem os MESMOS prints (lampada emissive visivel, superficie escura, sem GL error).
- Corrente de consumo confirmada: q_sphere(STYPE_LIGHTSOURCE) -> add_light -> gate R2FLAG_R1LIGHTS (se bStatic) -> Export(package) -> v_point/v_spot/v_shadowed.
- Pendencia adicional: mesmo no Mundo 1, q_sphere exige sector_id valido; se a portabilidade quebrar associacao de setor de luz estatica, ela e pulada (continue) mesmo inserida.
- Proximo: ler linchpin set_active + rabo do relatorio (I/J/K/L/M/N) para escolher Mundo 1 ou 2 e o caminho de correcao (config vs codigo).
- color=(255,255,255) permanece anomalia secundaria; nao misturar agora.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco LINCHPIN-SPATIALBASE (20270101_004547)

- Foco: iluminacao dinamica em interiores.
- Linchpin vazio em light.cpp NAO confirma Mundo 2; logica pode estar inline em light.h ou em SpatialBase.
- Construtor light::light() : SpatialBase(...) so referencia o espaco, nao insere.
- Pergunta unica: onde uma light entra no SpatialSpace? set_active inline chama insert_this? SpatialBase insere sozinho? Ou a insercao esta perdida para luz estatica?
- Proximo: probe read-only de light.h (inline), SpatialBase (header+cpp), repo-wide insert_this, git log -S set_active/insert_this.
- color=(255,255,255) permanece anomalia secundaria; nao misturar agora.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco ISPATIAL-REGISTER-LINCHPIN (20270101_005232)

- Foco: iluminacao dinamica em interiores.
- Correcao: set_active NAO e inline (declarado override em light.h, definido em .cpp a localizar repo-wide). Secao C anterior pegou forward decl em PHObject.h; definicao real em xrCDB/ISpatial.
- Tres cenarios agora (nao dois):
  C1: SpatialBase ctor registra e register nao depende do tipo no momento -> luz no spatial -> add_light -> gate r2_allow_r1_lights off mata. Causa=CONFIG. Teste barato (ltx, sem rebuild).
  C2: ctor nao registra; registro so via set_active/spatial_move. Se set_active(true) no Load registra -> vira C1. Se nao -> storage morto. Causa=CODIGO (insert/export perdido).
  C3: ctor registra MAS register depende do tipo, e spatial.type ainda e default no base ctor (ordem de init C++) -> luz cai no bucket errado -> q_sphere(STYPE_LIGHTSOURCE) nunca acha -> add_light nunca roda. Causa=CODIGO sutil (ordem de inicializacao). Sem erro, sem crash.
- Todos os tres produzem os mesmos prints (lampada emissive visivel, superficie escura, sem GL error).
- Perguntas decisivas: Q1 SpatialBase(space) chama spatial_register()? Q2 spatial_register usa spatial.type para escolher bucket? Q3 set_active(true) chama register/insert?
- Proximo: ler ISpatial.cpp 18-140 + ISpatial.h (SpatialBase/ISpatial_DB) + set_active repo-wide + light.cpp 195-235 + q_sphere filtro por tipo.
- color=(255,255,255) permanece anomalia secundaria; nao misturar agora.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco SETACTIVE-LINCHPIN-FINAL (20270101_011325)

- Foco: iluminacao dinamica em interiores.
- Q1 CONFIRMADO: SpatialBase ctor NAO registra (node_ptr=NULL, so guarda space). Luz nao entra no spatial na criacao.
- Q2 CONFIRMADO: spatial_register usa insert(this) PELA ESFERA; tipo e lido na query, nao na insercao. Cenario C3 (bug de ordem de init de tipo) MORTO.
- Erro meu corrigido: grep anterior filtrou so *.cpp e perdeu a definicao de light::set_active (provavel inline IC em light.h). Destructor chama set_active(false), pista forte de par register/unregister.
- Linchpin real: set_active(true) chama spatial_register()? Sim -> C1 (causa=CONFIG r2_allow_r1_lights, teste barato ltx). Nao -> C2 (causa=CODIGO insert perdido, precisa patch+build).
- Proximo: ler set_active em light.h + light.cpp (agora incluindo .h), repo-wide spatial_register, git log -S spatial_register.
- color=(255,255,255) permanece anomalia secundaria; nao misturar agora.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco ENVIRONMENT-MAP-AND-LINCHPIN-CLOSED (20270101_011945)

- Foco: iluminacao dinamica em interiores (sintoma A: lampada emissive acesa + superficie escura).
- LINCHPIN FECHADO POR CODIGO: light::set_active(true) chama spatial_register() -> insert(this). C2 (storage morto) MORTO. C3 MORTO. C1 VERDADEIRO.
- Corrente fechada: Load -> set_active(true) -> register -> q_sphere acha -> add_light -> gate (bStatic && !R2FLAG_R1LIGHTS) -> r2_allow_r1_lights off => return antes de Export -> sem accum -> parede escura, sem GL error.
- Causa PROVAVEL = config r2_allow_r1_lights off. MAS condicionada a confirmar o AMBIENTE dos prints.
- RISCO DE FALSO POSITIVO: ~/xray-16 + /sdcard/XRay/user_android_display.ltx = build NATIVO Android. Se os prints forem do WINLATOR, o ltx correto e OUTRO (prefixo Wine). Editar o ltx nativo = sessao perdida.
- Pergunta binaria ao usuario: prints = nativo Android OU Winlator?
- Plano B honesto (se ligar config NAO acender): proximo suspect = sector_id de luz estatica (break independente do gate). Anotado, nao misturado.
- Sintoma SEPARADO (nao tocar agora, um por vez): "luz vazando / sombras nos lugares das luzes" = possivel luz DINAMICA nao-estatica com problema de stencil/portal. Pendencia futura.
- color=(255,255,255) permanece anomalia secundaria; nao misturar.
- Nenhum source alterado, nenhum config alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco BAK-GATE-CENSUS (20270101_012337)

- Ambiente CONFIRMADO (confianca alta): prints = NATIVO Android. Log atual (12-30) e menu-only; os prints sao da sessao 12-05 cujo log hoje e o .bak, com render_diag.txt armado (mtime 12-05 00:07).
- Mina de ouro: .bak (12-05 20:28) = log nativo de interior com [LIGHTDIAG] ativo. Minerar read-only ANTES de qualquer sessao nova.
- Separacao de FENOMENOS (nao misturar):
   F1 escuridao = luzes ESTATICAS de mapa mortas pelo gate r2_allow_r1_lights off em add_light (nunca chegam em accum_point).
   F2 color=255 = luzes DINAMICAS (range pequeno) que PASSAM pelo gate, sao logadas, mas com cor errada. Bug SEPARADO.
- Predicao falsificavel no .bak: [LIGHTDIAG] deve mostrar MUITAS entradas pequenas (range~5 color=255) e POUCAS/NENHUMA grande (range de sala). Se aparecer luz GRANDE de sala em [LIGHTDIAG], hipotese do gate CAI (culpado volta a ser shader/stencil/sector) e reabrimos.
- Lógica-chave: [LIGHTDIAG] so roda em accum_point => so roda p/ luz que passou pelo gate. Ausencia de luzes grandes no log = elas foram mortas antes.
- D0 (se existir da 12-05): LogLightStatic so roda DEPOIS do gate => bStatic=1 no d0 implicaria flag ON naquela sessao; ausencia de bStatic=1 consistente com flag OFF.
- PROXIMO PASSO (apos censo): se censo confirmar F1, teste de config CONTROLADO no NATIVO: backup .bak do user_android_display.ltx; mudar SO r2_allow_r1_lights off->on; carregar MESMO interior; 3 prints nomeados; restaurar; comparar. PASSA=paredes acendem. FALHA=Plano B sector_id (leitura read-only, sem 2a sessao). Requer autorizacao do usuario p/ mudar config + abrir sessao.
- Nenhum source alterado, nenhum config alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco F1-LOG-CONFIRM-BASELINE (2027-01-01_012835)

- Foco: iluminacao dinamica em interiores.
- F1 CONFIRMADO POR LOG (discriminador tipo/sombra): ausencia de type=1 shadow=1 (POINT+sombra = estatica de sala, por Load set_type(POINT)+set_shadow(true)) em [LIGHTDIAG] do .bak (12-05). Estaticas de sala mortas no gate r2_allow_r1_lights off antes de accum_point.
- F2 ISOLADO: color=255 so em type=1 shadow=0 range=5 (dinamica que PASSOU pelo gate). Bug de cor em dinamica, SEPARADO de F1.
- Incerteza residual a fechar neste bloco: (a) valores do enum POINT/OMNIPART; (b) existe caminho criando luz de sala como OMNIPART? Se nao, as 14 type=3 shadow=1 sao particulas, nao lampadas -> gate confirmado sem ambiguidade.
- Baseline FPS do .bak (flag OFF, interior escuro) extraido p/ comparar com teste flag ON: criterio = acendeu E manteve ~60?
- d0 (lightdiag_d0.txt) mtime 12-30 = menu-only; NAO usado p/ confirmar gate.
- PROXIMO (fronteira que muda estado; requer autorizacao explicita): teste de config CONTROLADO no NATIVO: backup .bak do user_android_display.ltx; mudar SO linha 272 r2_allow_r1_lights off->on; carregar MESMO interior; 3 prints nomeados + log captura FPSMETER; comparar visual e FPS vs baseline. PASSA=F1 confirmado visualmente + custo FPS medido. FALHA=Plano B sector_id (read-only, sem 2a sessao).
- AVISO HONESTO: ligar a flag = DIAGNOSTICO+MEDICAO de viabilidade, nao correcao final. Se custar FPS demais, correcao real = codigo/lightmap/hybrid (discutir depois, com dado).
- Nenhum source alterado, nenhum config alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco LIGHTDIAG-REAL-DISTRIBUTION (2027-01-01_013332)

- Foco: iluminacao dinamica em interiores.
- CORRECAO DE ERRO MEU: greps anteriores usaram padrao adjacente type=N shadow=M, que NAO casa o formato real de [LIGHTDIAG] (type=N pos=... range=... color=... shadow=M). O "type=1 shadow=1 = 0" anterior era TRIVIAL, nao evidenciava nada. Os 360/14 do censo eram de OUTRO formato (adjacente), provavelmente [MUZZLELIGHT3], nao [LIGHTDIAG].
- Enum CONFIRMADO (Render.h): DIRECT=0 POINT=1 SPOT=2 OMNIPART=3 REFLECTED=4.
- Assinatura estatica de sala (Load): POINT(1)+shadow(1). [LIGHTDIAG] so roda em accum_point => presenca = chegou ao accum.
- Pergunta decisiva (metodo correto via sed): existe ALGUMA linha [LIGHTDIAG] com shadow=1? type=1 shadow=1?
   0 shadow=1 em [LIGHTDIAG] => estaticas mortas ANTES do accum (gate r2_allow_r1_lights off). F1 confirmado de verdade.
   type=1 shadow=1 > 0 em [LIGHTDIAG] => estaticas passaram do gate mas sala escura => gate NAO e a causa; reabrir shader/stencil/sector.
- Teste de config CONTROLADO continua EM ESPERA ate esta distribuicao real confirmar F1 sem o bug de metodo.
- Nenhum source alterado, nenhum config alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco LIGHTDIAG-EMITTER-POSITIONAL (2027-01-01_014019)

- Foco: iluminacao dinamica em interiores.
- CORRECAO CONCEITUAL: POINT+sombra (estatica de sala) NUNCA e logada como type=1 shadow=1; em Export ela vira 6 OMNIPART type=3 shadow=1 com a MESMA pos. Logo type=1 shadow=1=0 era nao-probativo. Os 228 type=3 shadow=1 sao essas expansoes de luzes que PASSARAM do gate.
- Dado solido novo: 306 [LIGHTDIAG] com shadow=1 => luz com sombra CHEGA ao accum => pipeline de sombra nao esta globalmente morto (descarta "stencil quebrado em tudo" como causa unica).
- Ambiguidade que bloqueia F1: os 228 type=3 shadow=1 podem ser estaticas (flag ON em 12-05) ou torch (sempre passam). Discriminador = pos FIXA de alta contagem (estatica, multiplas coexistindo) vs pos MOVEL/baixa contagem (torch, uma fonte).
- Bloco read-only: emissor [LIGHTDIAG] (loga bStatic/NEW/MOVE?), noshadows config+default, default de r2_allow_r1_lights, posicional type=3 shadow=1 e type=1 shadow=0 color=255.
- Arvore pos-bloco: (i) posicional mostra varias pos FIXAS alta-contagem nos type=3 => estaticas passavam em 12-05 => flag ON => F1 NAO explica prints => reabrir eixo posterior (shader/sector/uniform/scissor), agora com dado de que sombra chega ao accum. (ii) so pos MOVEL/baixa-contagem => flag OFF em 12-05 => F1 candidata => proximo = teste off->on COM AUTORIZACAO. (iii) inconclusivo => teste off->on e o unico definitivo; proponho com autorizacao e nao abro mais read-only.
- color=255 (F2) = dinamica sem sombra; bug SEPARADO; nao misturar com F1.
- Nenhum source alterado, nenhum config alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco TYPE3-FINGERPRINT-DECIDES-F1 (2027-01-01_014529)

- Foco: iluminacao dinamica em interiores.
- Equivalencia logica fechada: existe type=3 shadow=1 com fingerprint ESTATICA (pos fixa + cor constante + multi-line) <=> flag R1LIGHTS estava ON em 12-05 <=> estaticas passaram do gate <=> F1 MORTA, culpado POSTERIOR. Se todos type=3 sao DINAMICOS (cor animando/branca/pos movendo) <=> consistente com flag OFF <=> F1 candidata.
- Default codigo: R2FLAG_R1LIGHTS AUSENTE no initializer => OFF. ltx atual: off. (ltx 12-05 desconhecido, sobrescrito em 12-30.)
- Discriminador estatica-vs-fogo/torch: cor CONSTANTE + pos SEM jitter ao longo dos frames = baked static; fogo/torch animam cor/pos.
- Basta UMA pos type=3 com cor_constante para matar F1.
- Arvore pos-bloco: (a) achou estatica => F1 MORTA; pivô read-only p/ eixo POSTERIOR (accum shader/uniform/stencil/sector/scissor das omnipart), SEM sessao. (b) so dinamico/inconclusivo => teste off->on e o unico definitivo; proponho com AUTORIZACAO e nao abro mais read-only. (c) log de camera presente => corrobora torch se pos track camera.
- Este e o ULTIMO read-only que discrimina sem sessao; alem dele so uma sessao controlada settle.
- color=255 (F2) vive em type=1 shadow=0; bug SEPARADO; nao misturar.
- Nenhum source alterado, nenhum config alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco F1-DEAD-PIVOT-OMNIPART-STENCIL (2027-01-01_015320)

- Foco: iluminacao dinamica em interiores.
- RELEITURA DECISIVA (secao 2 do bloco anterior): type=3 omnipart com cores CONSTANTES de alta contagem (75,75,26) incl. azul-acinzentado fluorescente = LAMPADAS ESTATICAS DE SALA que PASSARAM do gate e chegaram ao accum_point em 12-05. Fogueira animaria cor (cauda de baixa contagem); lanterna nao e azul-acinzentada nem vira omnipart.
- DOIS MODELOS EMPILHADOS:
   Camada1 (atual, barata): ltx 12-30 tem r2_allow_r1_lights OFF (+ default codigo OFF) => hoje estaticas morrem no gate.
   Camada2 (bug REAL dos prints): mesmo flag ON (12-05), estaticas entram no accum mas sala escura => falha POST-accum (stencil/RT/shader das omniparts no GLES).
- CONSEQUENCIA: o .bak de 12-05 JA E o experimento flag-ON. NAO ha necessidade de sessao p/ provar Camada2; prints+log ja mostram flag on, estaticas no accum, sala escura. Ligar flag so reproduziria 12-05 (estaticas voltam ao log, sala segue escura).
- PIVO: leitura read-only do caminho pos-accum: accum_point omnipart -> mascara de volume (stencil/Carmack) -> render target + anexo de stencil no GLES. E onde a suspeita ORIGINAL de stencil pousa de fato (nao contexto, nao flag, mas o RT/mascara da acumulacao).
- Bloco: (A) fingerprint por pos (awk, sed corrigido); (B) auditoria set_shadow (torch/muzzle NAO sombra => type=3 so estatica); (C) ordem [LIGHTDIAG] vs stencil em accum_point.cpp (logado=entrou accum ou stencil ok?); (D) localizar RT do accum + formato stencil GL.
- Falsificador mantido: se (B) revelar dinamica com set_shadow(true) E (A) mostrar flicker nas 4 pos, ambiguidade volta e so o teste off->on (autorizado) separa — mas ele testaria Camada1+persistencia Camada2, nao conserto.
- color=255 (F2) vive em type=1 shadow=0; bug SEPARADO; nao misturar.
- Nenhum source alterado, nenhum config alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco BAK-STENCILDIAG-OMNI-PATH (2027-01-01_015854)

- Foco: iluminacao dinamica em interiores.
- CAMADA2 PROVADA POR DADO (A+B+C): 3 lampadas estaticas de mapa (pos mundo fixa, cor constante, incl. fluorescente azul-cinza) viraram omnipart type=3, ENTRARAM no acumulador (logadas) em 12-05 com flag ON, e a sala seguiu escura nos prints. Gate NAO e a causa. Falha POST-acumulacao.
- tag=spot nos omniparts => estao roteadas por accum_spot.cpp (hacks C14/C15/C16/T2 de OMNIPART ja existem la). Eixo de leitura = accum_spot.cpp, nao accum_point.cpp.
- log_light_diag dispara ANTES de set_Stencil/draw_volume => "logado" = entrou na funcao, NAO = stencil funcionou.
- LACUNA MINHA CORRIGIDA: [STENCILDIAG] nunca foi grepado no .bak. render_diag.txt armado 12-05 00:07; .bak interior 12-05 20:28 => [STENCILDIAG] pode ja conter stencilSize/ref/mask/wmask do acumulador DURANTE o interior. LEITURA DE MAIOR VALOR, SEM SESSAO.
- Arvore pos-bloco: (i) stencilSize=0 no acumulador => mecanismo Camada2 = RT do accum sem anexo de stencil (ou attach falhando) => mascara de volume ineficaz, sem GL error. (ii) stencilSize=8 mas ref/mask/wmask ou dwLightMarkerID errados => Carmack reverse com marcador invalido => EQUAL nunca passa. (iii) fbStatus != 0 => framebuffer incompleto no accum. (iv) nenhum [STENCILDIAG] no .bak => gate de log nao disparou no accum; ai o proximo passo e ler accum_spot/glSH_RT a fundo (read-only) e, se insuficiente, UMA sessao minima com [STENCILDIAG] ja armado (pedindo autorizacao).
- color=255 (F2) vive em type=1 shadow=0 (provavel light_omni do torch, set_shadow(false)); bug SEPARADO; nao misturar.
- Nenhum source alterado, nenhum config alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco STENCIL-MASK-ORDER-PROBE (2027-01-01_020157)

- Foco: iluminacao dinamica em interiores.
- Camada2 refinada: stencilSize=8, stencilObj=2, fbStatus=0x8CD5 (COMPLETE), err=0x0 em 6000 amostras do .bak. NAO e ausencia de stencil. O buffer existe e esta anexado.
- ANOMALIA CENTRAL: P3-mask-back loga mask(leitura)=0x1 wmask(escrita)=0xFF, enquanto a caligrafia D3D original do passe traseiro e writeMask=0x01 readMask=0xff. Possivel inversao write/read no wrapper GL ou nos literais de accum_spot.cpp para OMNIPART.
- Mecanismo candidato: escreve em todos os bits mas le so bit0 => increments corrompem bits altos do marcador => shade EQUAL(mask=0xFF, ref=marker) nunca casa => 0 pixels iluminados, sem GL error. Explica por que flag ON (12-05) ainda dava sala escura.
- Contexto de risco: omniparts rodam por accum_spot.cpp (tag=spot) que tem hacks Android C14/C12/C16/T2 no caminho OMNIPART. Eixo de leitura = set_Stencil no GL + literais em accum_spot.cpp.
- Bloco read-only: (1) assinatura set_Stencil GL; (2) mapeamento glStencilMask/glStencilValueMask/glStencilFunc; (3) assinatura D3D de referencia; (4) literais reais em accum_spot.cpp; (5) contraste accum_point.cpp; (6) rotulos mask/wmask do log; (7) git log -S; (8) marker= nos logs C14/SPOTLIGHT3 OMNIPART.
- Arvore pos-bloco: (i) wrapper GL inverte write/read => fixo cirurgico no mapeamento. (ii) literais de accum_spot.cpp trocados nos hacks => fixo nos calls OMNIPART. (iii) ordem correta mas ref/marker inconsistentes => seguir para dwLightMarkerID/wrap 8-bit. Em todos os casos ainda read-first ate fechar o mecanismo; sessao so depois, se necessario, e para medir conserto, nao para descobrir causa.
- color=255 (F2) segue SEPARADO em type=1 shadow=0; nao misturar.
- Nenhum source alterado, nenhum config alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco STENCIL-ABI-ROOT-PROBE (20270101_121018)

- Foco: iluminacao dinamica em interiores (Camada2 pos-accum).
- Estado anterior: stencil existe (stencilSize=8, stencilObj=2, fbStatus=0x8CD5 COMPLETE, err=0x0). NAO e ausencia de buffer.
- Anomalia central: P3-mask-back loga readMask=0x01 writeMask=0xFF; Carmack canônico espera writeMask=0x01 readMask=0xFF.
- Wrapper GL parece internamente consistente: _mask -> glStencilFunc(readMask), _writemask -> glStencilMask(writeMask).
- Duas raizes candidatas:
  A) ABI mismatch backend-wide: codigo compartilhado escrito contra ordem D3D (writeMask,readMask,fail,zfail,pass), GL usa (readMask,writeMask,fail,pass,zfail). Isso quebraria volumes de luz silenciosamente.
  B) Literais errados localizados nos hacks OMNIPART de accum_spot.cpp (C14/C16/T2).
- Este bloco read-only compara: definicoes set_Stencil em GL/D3D/DX11, chamada SetStencil real, mapeamento glStencilFunc/Mask/Op, blocos exatos accum_spot/accum_point, call sites STENCILDIAG, git log, marker= OMNIPART.
- Se A confirmado: conserto cirurgico no wrapper GL (alinhar ordem/semantica ao D3D) ou adapter central; nao patchar cada call site.
- Se B confirmado: conserto localizado nos literais/passes OMNIPART em accum_spot.cpp.
- color=255 (F2) permanece SEPARADO em type=1 shadow=0; nao misturar.
- Nenhum source alterado, nenhum config alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco STENCIL-VOLUME-MECHANISM-PROBE (20270101_122308)

- Foco: iluminacao dinamica em interiores (Camada2 pos-accum).
- CORRECAO HONESTA: hipotese de inversao mask/writemask no wrapper GL foi refutada. GL e DX11 usam mesma assinatura: (enable,func,ref,mask,writemask,fail,pass,zfail). O estado P3 observado corresponde aos call sites XRay.
- Estado atual: stencil existe, FB completo, luzes estaticas chegam ao accum, mas nao iluminam. Defeito esta no mecanismo do volume pos-accum.
- Suspeitos priorizados:
  1) ConvertStencilOp/ConvertCmpFunction mapeamento errado (REPLACE/KEEP/LEQUAL/EQUAL).
  2) Cull mode/winding invertido no port GL (D3DCULL_CW/CCW vs GL_FRONT/BACK + frontFace/projection flip).
  3) Depth state errado nos mask passes (zfail REPLACE depende de depth fail correto).
  4) Scissor/DBT cortando draw_volume.
  5) Shader/elemento de acumulacao OMNIPART errado (s_point/s_accum_point/C14/C16/T2).
  6) dwLightMarkerID inconsistente ou bit 7/MSAA interferindo.
- Este bloco read-only le: STENCILDIAG2 depth/cull/blend; Convert*; set_CullMode; blocos exatos accum_spot/accum_point; enable_scissor/dbt/draw_volume; dwLightMarkerID; phase_accumulator; git log curto.
- color=255 (F2) permanece SEPARADO em type=1 shadow=0; nao misturar.
- Nenhum source alterado, nenhum config alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco CULL-FRONTFACE-ROOT-PROBE (20270101_123635)

- Foco: iluminacao dinamica em interiores (Camada2 pos-accum).
- Novo suspeito principal: frontFace=GL_CCW no OpenGL, enquanto convencao D3D/XRay parece tratar CULL_CW=back e CULL_CCW=front. Se ConvertCullMode nao compensar, passes de mascara do volume ficam invertidos.
- Mecanismo candidato: back/front faces trocadas no Carmack reverse => stencil nao marca interior correto => shade EQUAL(dwLightMarkerID) nunca casa => luz entra no accum mas nao ilumina, sem GL error.
- Este bloco read-only le: ConvertCullMode, set_CullMode GL, glFrontFace, STENCILDIAG2 por pt, STENCILDIAG por pt, sequencia cull/stencil/draw_volume em accum_spot/accum_point, phase_accumulator, draw_volume, git log.
- Decisao: se P3-mask-back/P3-mask-front mostrarem cull invertido ou ConvertCullMode mapear semanticamente errado, causa raiz = cull/front-face port bug. Conserto cirurgico no backend GL (ConvertCullMode ou glFrontFace global, apos auditar).
- Se cull estiver correto, proximo eixo: depthFunc/depthWrite/colorMask/blend nos P3, scissor/DBT, shader OMNIPART, dwLightMarkerID.
- color=255 (F2) permanece SEPARADO em type=1 shadow=0; nao misturar.
- Nenhum source alterado, nenhum config alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco OMNI-PATH-PROJECTION-FLIP (20270101_165732)

- Foco: iluminacao dinamica em interiores (Camada2 pos-accum).
- ConvertCullMode nao parece invertido por si so: D3DCULL_CW->GL_BACK e D3DCULL_CCW->GL_FRONT podem estar corretos se faces front D3D forem back GL. P3-mask-back/front observados sao coerentes com back/front.
- Mas nao ha glFrontFace no renderer GL; permanece risco de flip de projecao/view invalidar winding. Precisa confirmar.
- ACHADO CRITICO: log_stencil_diag P3 aparece em accum_point.cpp, mas OMNIPART falhantes rodam por accum_spot.cpp (tag=spot type=3). Se accum_spot nao tem log_stencil_diag, os P3 observados podem nao cobrir as lampadas escuras.
- Proximo read-only: confirmar call sites log_stencil_diag; ler accum_spot 100-330 e 500-610; extrair secoes G/H/I/J/K do REP anterior; corrigir STENCILDIAG2 para P3-shade/depthWrite/blend/colorMask; procurar flips de projecao; ler draw_volume e shader selection OMNIPART.
- Arvore: (1) accum_spot sem estado correto/sem instrumentacao => patch localizado ou instrumentacao minima. (2) accum_spot correto mas projecao inverte winding => fix backend-wide de frontFace/cull. (3) P3-shade/depth/color errado => fix de estado do accumulator. (4) tudo correto no codigo => sessao minima diagnostica somente para medir OMNIPART, com autorizacao.
- color=255 (F2) permanece SEPARADO em type=1 shadow=0; nao misturar.
- Nenhum source alterado, nenhum config alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco OMNI-VS-POINT-DIFF (20270101_171134)

- Foco: iluminacao dinamica em interiores (Camada2 pos-accum).
- Metodo corrigido: NAO ler fragmentos no chat. Script redutor extrai so os fatos decisivos.
- Pergunta unica: qual a DIFERENCA ESTRUTURAL entre POINT (funciona) e OMNIPART/SPOT (falha)?
- Se diferenca for estrutural (spot-projetivo em luz esferica): bug de design do caminho.
- Se diferenca for pontual (estado GL faltando): patch cirurgico.
- Se SPOT nao tem log_stencil_diag: leitura de codigo NAO resolve; precisa runtime.
- color=255 (F2) permanece SEPARADO; nao misturar.
- Nenhum source alterado, nenhum config alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco OMNI-OPENCODE-TASK-PREP (20270101_175453)

- Foco: iluminacao dinamica em interiores (Camada2 pos-accum).
- Metodo corrigido: chat nao recebe mais fragmentos de codigo. Trabalho pesado vai para script redutor + Opencode.
- Redutor fechou: OMNI/SPOT em accum_spot.cpp tem log_stencil_diag=0, returns=2, shadow_constants=10, g_accum_point=3; POINT em accum_point.cpp tem log_stencil_diag=10, shadow_constants=0, returns=0.
- Conclusao: leitura fragmentada nao resolve. Precisa de mapa completo do caminho OMNIPART + instrumentacao runtime ou patch de falsificacao.
- Task criada para Opencode: /sdcard/XRay/debug/opencode_tasks/omni_state_machine_and_instrumentation_plan.md
- Saidas esperadas do Opencode: summary <=80 linhas, report completo, diff de instrumentacao, diff opcional force-point-path.
- Nenhum source alterado, nenhum config alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.
- color=255 (F2) permanece SEPARADO em type=1 shadow=0; nao misturar.

## Bloco OMNI-INSTRUMENTATION-NEXT-ACTION (20270101_183701)

- Foco: iluminacao dinamica em interiores (Camada2 pos-accum).
- Opencode fechou o mapa estrutural do caminho OMNIPART em accum_spot.cpp.
- Fato: existem 2 caminhos OMNIPART shadowed (near point-style e far spot-projetivo); nenhum tem log_stencil_diag.
- Fato: prints originais caem majoritariamente no caminho far (dist ~6.9/8.9), com m_shadow/m_lmap/m_texgen_J.
- Decisao metodologica: proximo passo nao e mais leitura fragmentada; e medicao runtime via instrumentacao passiva.
- Recomendado: aplicar dlgfix2_omni_instrumentation_proposed.diff, build GH Actions, 1 sessao curta, redutor de log, decisao.
- Falsificacao (force point-path) fica como segundo passo, caso a instrumentacao aponte caminho estruturalmente errado ou seja inconclusiva.
- Runbook criado: /sdcard/XRay/debug/runbooks/omni_instrumentation_runbook.md
- Nenhum source alterado, nenhum config alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.
- color=255 (F2) permanece SEPARADO; nao misturar.

## Bloco OMNI-INSTRUMENTATION-APPLIED (20270101_190259)

- Autorizacao do usuario: AUTORIZO_INSTRUMENTACAO.
- Acao: aplicar dlgfix2_omni_instrumentation_proposed.diff em accum_spot.cpp.
- Escopo: apenas logs/contadores de diagnostico; nenhuma alteracao de render state.
- Backup: src/Layers/xrRender_R2/r3_rendertarget_accum_spot.cpp.pre_omni_instr_20270101_190258.bak
- Validacao: dry-run ok; nenhum arquivo inesperado; nenhuma remocao nao-comentario.
- Proximo: commit/push, GitHub Actions build tecnica, sessao curta no interior, reducer de log.
- color=255 (F2) permanece SEPARADO em type=1 shadow=0; nao misturar.

## Bloco OMNI-INSTR-INCOMPLETE-REGEN-TASK (20270101_191115)

- BUG MEU DE VERIFICACAO: grep -c retorna exit 1 quando conta 0; || echo 0 duplicou o zero; comparacao = "0" falhou; declarou COMPLETA erroneamente. Corrigido para ; true.
- Verificacao corrigida confirma: instrumentacao INCOMPLETA no commit a8e66dea1. Apenas contadores g_omni_ presentes; log_stencil_diag(P3-omni-*) ausente.
- Diagnostico do diff: ver diff_contem_log_stencil_diag (resultado acima) para saber se o diff tinha os hunks de log ou se o Opencode gerou diff incompleto.
- Backup restaurado. Source voltou ao estado pre-instrumentacao.
- Task criada para Opencode regerar diff completo: /sdcard/XRay/debug/opencode_tasks/omni_instrumentation_diff_regen.md
- Proximo: Opencode gera dlgfix2_omni_instrumentation_v2.diff; aplicar, validar, commit/push; entao build GH Actions.
- Build NAO deve ser disparado ate instrumentacao completa confirmada por verificacao corrigida.
- color=255 (F2) permanece SEPARADO; nao misturar.

## Bloco OMNI-V2-REPAIR-VALIDATION (20270101_193150)

- Foco: iluminacao dinamica em interiores (Camada2 pos-accum).
- Diagnostico: diff antigo malformado para git apply; patch parcial com fuzz; candidato hunk-a-hunk correto.
- Acao deste bloco: gerar/validar dlgfix2_omni_instrumentation_v2.diff sem tocar source real.
- Validacoes: patch -F0, git apply --check, contagens exatas, duplicatas, remocoes, escopo diagnostico.
- color=255 (F2) permanece SEPARADO; nao misturar.
- Nenhum source real alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco OMNI-V3-INSTRUMENTATION-APPLIED (20270101_194106)

- Autorizacao previa do usuario: AUTORIZO_INSTRUMENTACAO.
- Acao: aplicar dlgfix2_omni_instrumentation_v2.diff em accum_spot.cpp com auditoria corrigida.
- Escopo: apenas logs/contadores diagnosticos; nenhuma alteracao de render state.
- Backup limpo: /data/data/com.termux/files/home/xray-16/src/Layers/xrRender_R2/r3_rendertarget_accum_spot.cpp.pre_omni_v3_20270101_194105.bak
- Auditoria primaria backup->real: zero remocao nao-comentario; apenas adicoes diagnosticas; zero duplicatas.
- Auditoria secundaria HEAD parcial->real: remocoes so aceitas se compensadas por readicoes (net multiset).
- Contagens finais: log_stencil_diag=3 P3-omni=3 back=1 front=1 shade=1 g_omni_=10 defs=5 incs=5.
- HEAD anterior parcial a8e66dea1 nao deve ser usado para build; novo commit substitui logicamente.
- Proximo: GitHub Actions build tecnica; sessao curta no interior; reducer de log P3-omni.*
- color=255 (F2) permanece SEPARADO em type=1 shadow=0; nao misturar.

## Bloco OMNI-COVERAGE-CHECK (20270101_194425)

- Foco: iluminacao dinamica em interiores (Camada2 pos-accum).
- V3 aplicado: commit d777a062c push OK; auditorias backup->real e HEAD parcial->real passaram.
- ALERTA METODOLOGICO: contextos impressos sugerem logs P3-omni apenas no caminho near sphere/g_accum_point. Falta confirmar cobertura do caminho far draw_volume, onde estavam as lampadas dist ~6.9/8.9.
- Este bloco e read-only: classifica cada P3-omni como near_sphere ou far_draw_volume e decide se pode ir para build.
- Se FAIL_FAR_MISSING_NEAR_ONLY: nao usar build do commit d777a062c para sessao; adicionar logs far antes de build.
- color=255 (F2) permanece SEPARADO; nao misturar.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco OMNI-FAR-OPENCODE-TASK-PREP (20270101_194929)

- Foco: iluminacao dinamica em interiores (Camada2 pos-accum).
- Coverage check falhou: d777a062c instrumenta apenas NEAR sphere/g_accum_point/DU_SPHERE; FAR draw_volume sem P3-omni.
- Decisao: nao usar build d777a062c para sessao; cancelar/ignorar se ja disparou.
- Proximo: Opencode executa task ultra-restrita para adicionar apenas P3-omni-far-mask-back/front/shade-nonmsaa.
- Task: /sdcard/XRay/debug/opencode_tasks/omni_far_instrumentation_v4.md
- Validacao independente obrigatoria antes de aplicar/commit/push/build.
- color=255 (F2) permanece SEPARADO; nao misturar.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco OMNI-FAR-V4-APPLIED (20270101_200305)

- Foco: iluminacao dinamica em interiores (Camada2 pos-accum).
- Autorizacao previa: AUTORIZO_INSTRUMENTACAO.
- Acao: aplicar dlgfix2_omni_far_instrumentation_v4.diff em accum_spot.cpp.
- Escopo: apenas 3 logs FAR OMNIPART antes de draw_volume; nenhuma alteracao de render state.
- Backup: /data/data/com.termux/files/home/xray-16/src/Layers/xrRender_R2/r3_rendertarget_accum_spot.cpp.pre_omni_far_v4_20270101_200303.bak
- Validacao independente: patch -F0 ok; git apply --check ok; near intacto; far=1/1/1; total_diag=6; total_omni=6; g_omni_=10; zero remocao; zero adicao fora do escopo.
- Commit anterior d777a062c era NEAR-only e nao deve ser usado para sessao diagnostica.
- Proximo: GitHub Actions build tecnica do novo commit; sessao curta no interior; reducer P3-omni-far-*.
- color=255 (F2) permanece SEPARADO em type=1 shadow=0; nao misturar.

## Bloco OMNI-CHECKS-RED-ISOLATION (20270101_202609)

- Foco: iluminacao dinamica em interiores (Camada2 pos-accum).
- Commit 86a104bec no remote OK (push confirmado). Selo de checks = VERMELHO 23/60.
- NAO confirmado ainda se a falha atinge o job Android/OpenGL (o unico que importa para o objetivo).
- Fato dos probes: mismatch de assinatura log_stencil_diag: GL=1 param (glR_Backend_Runtime.h:21), DX11=2 params (dx11R_Backend_Runtime.h:453). Chamadas novas em accum_spot.cpp usam 1 param.
- accum_point.cpp JA usava 1 param antes (commit 0eb02d295, "for GL renderer"); logo as 23 falhas podem ser preexistentes/gating, nao necessariamente do FAR.
- Experimento decisivo (browser, sem log): comparar checks de e84cb8b45 (base), d777a062c (+NEAR), 86a104bec (+FAR).
- Regra: se job Android/GL passar em 86a104bec -> seguir para sessao; falhas em outros targets = ruido de matriz (documentar, nao bloquear).
- Regra: se job Android/GL falhar -> copiar ~10 linhas de erro; corrigir gating/assinatura com #ifdef minimo, sem tocar render state.
- Proxima acao do usuario: listar jobs+status de 86a104bec e d777a062c no browser; identificar job Android/GL.
- color=255 (F2) permanece SEPARADO em type=1 shadow=0; nao misturar.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco OMNI-CHECKS-CORRECTION-ANDROID-MANUAL (20270101_202909)

- CORRECAO DE PREMISSA: o selo vermelho 23/60 no 86a104bec NAO e do workflow Android. Print do usuario prova que Android e workflow_dispatch manual e o ultimo run (#234) foi no e84cb8b (base limpa), ha 2 dias, com Sucesso + 2 artefatos.
- Fato: os 23/60 sao checks automaticos de outros targets (Windows/Linux/DX11). Irrelevantes para o objetivo (APK Android/GL). Documentados como ruido de matriz.
- Risco evitado: botao "Executar novamente" do #234 rebuilda e84cb8b SEM instrumentacao FAR. NAO usar. Disparar via Run workflow na branch (pega HEAD remoto = 86a104bec).
- Assinatura: build Android usa xrRenderGL, log_stencil_diag de 1 param (glR_Backend_Runtime.h:21); chamadas FAR usam 1 param; deve compilar. Falhas DX11 (2 params) nao afetam Android.
- Proxima acao: confirmar HEAD remoto = 86a104bec (probe ls-remote); disparar Android manualmente na branch; aguardar run novo; trazer run#/commit/status/artefatos (ou 10 linhas de erro se falhar).
- color=255 (F2) permanece SEPARADO em type=1 shadow=0; nao misturar.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco ANDROID-RUN235-DISPATCHED (20270101_203619)

- Foco: iluminacao dinamica em interiores (Camada2 pos-accum).
- Workflow Android #235 disparado manualmente (workflow_dispatch) no commit 86a104bec, branch diag/dlgms-menu60-20261228_124931.
- Job: Android arm64-v8a API 26 (NDK + APK). Status no momento do registro: Em processamento (fila de runner, duracao 0s aparente = normal).
- Este run substitui o #234 (que era base limpa e84cb8b, SEM instrumentacao). NAO usar APK do #234.
- Expectativa: ~12min de build apos sair da fila. Ao final, trazer run#/commit/status/artefatos (Sucesso) ou 10 linhas de erro (Falha).
- Se Sucesso: proximo passo = instalar APK 86a104bec, armar /sdcard/XRay/render_diag.txt, sessao curta no interior, reducer P3-omni-far-*.
- Se Falha: copiar ~10 linhas do erro do job Android; corrigir gating/assinatura com #ifdef minimo, sem tocar render state; re-disparar.
- color=255 (F2) permanece SEPARADO em type=1 shadow=0; nao misturar.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco ANDROID-RUN235-SUCCESS (20270101_204750)

- Foco: iluminacao dinamica em interiores (Camada2 pos-accum).
- Android #235 no commit 86a104bec: SUCESSO (9min32s), 2 artefatos. Job Android arm64-v8a API 26 (NDK + APK) passou.
- Confirma plano A: assinatura GL de 1 param compila com chamadas FAR; os 23/60 vermelhos eram ruido de matriz (DX11/D3D9 = 2 params), nao bloqueiam Android.
- APK util = artefato do #235 (86a104bec). NAO usar APK do #234 (e84cb8b, sem instrumentacao).
- Proximo passo: sessao diagnostica curta no MESMO interior dos prints (lampadas dist ~6.9/8.9), com gate /sdcard/XRay/render_diag.txt armado; capturar 3 prints; fechar; rodar reducer FAR corrigido; trazer so saida curta.
- Regra: nenhuma alteracao de render state antes do log FAR. Sessao e so medicao.
- color=255 (F2) permanece SEPARADO em type=1 shadow=0; nao misturar.
- Nenhum source alterado, nenhum build/commit/push neste bloco.

## Bloco SCISSOR-TRANSFORM-HYPOTHESIS (20270101_212413)

- Foco: iluminacao dinamica em interiores (Camada2 pos-accum).
- LOG FAR PROVOU estado GL dos 3 passes far CORRETO: cull BACK/FRONT/BACK, masks LEQUAL dw0 color0000 blend0, shade ALWAYS dw0 color1111 blend ONE+ONE ADD. FB 0x8CD5, err 0x0, 952x3 simetrico.
- Hints apagados: SAME_CULL, MASK_DEPTH_ALWAYS, MASK_COLOR_WRITE, SHADE_DEPTH_WRITE, SHADE_NO_BLEND. Causa FORA do medido.
- Candidatos: (1) scissor Y-flip D3D-top-left vs GL-bottom-left cortando rasterizacao [MAIS PROVAVEL, classico de port]; (2) ops [improvavel, cadeia ja validada]; (3) transform degenerada do draw_volume far.
- Este bloco read-only NAO busca erro no codigo; verifica hipotese de conversao scissor (log nao mede) + transform do volume. Escopo: enable_scissor, set_Scissor GL, draw_volume, glViewport/flip.
- Decisao: se set_Scissor GL sem flip de Y e enable_scissor usa rect top-left -> causa=scissor flip ausente; patch cirurgico glScissor(x,H-y-h,w,h). Se flip presente -> refutado; v5 mede scissor box real + ops em runtime.
- color=255 (F2) permanece SEPARADO; nao misturar.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco OMNI-GEOM-SCISSOR-CLOSE (20270101_215845)

- Foco: iluminacao dinamica em interiores (Camada2 pos-accum).
- REFUTADO por dado: set_Scissor(Irect*) no GL TEM flip Y (glR_Backend_Runtime.h:694/697). Hipotese scissor-flip-ausente morta.
- SetViewport global sem flip, mas full-screen nao precisa. SetViewportScissor sem flip e helper so de shadow-map cell (confirmar que accum_spot nao chama).
- LOG FAR provou estado GL dos 3 passes correto; causa e o que o log NAO mede: (A) geometria far, (B) constantes/shader far, (C) rect do enable_scissor.
- Candidato mais elegante: (A) g_accum_omnipart/DU_SPHERE_PART pode nao existir/vazio no GL; near usa g_accum_point/DU_SPHERE (geometria diferente). Se far nao rasteriza, sala escura sem erro/estado errado.
- Este bloco read-only fecha (A) existencia/criacao de g_accum_omnipart e (C) corpo do enable_scissor; da indicio leve em (B). Nao e varredura: escopo em 3 simbolos + 1 funcao.
- Se (A)/(C) nao fecharem: proximo passo e RUNTIME (medir scissor box efetivo + se volume rasterizou + constantes). Nao fingirei que leitura resolve tudo.
- color=255 (F2) permanece SEPARADO; nao misturar.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco FORCE-PP-VALIDATE (20270101_220315)

- Foco: iluminacao dinamica em interiores (Camada2 pos-accum).
- (A) geometria far REFUTADA por dado: g_accum_omnipart criado (r2_rendertarget.cpp:494-495); DU_SPHERE_PART valido (82/160). Proxy omni_create_hits=0 era falso negativo.
- (C) scissor REFUTADA por dado: enable_scissor faz return near_intersect ANTES do #if 0; bloco set_Scissor(&R) esta compilado FORA. Hint C era enganoso.
- (B) VIVA e forte: caminho far OMNIPART usa SE_MASK_SPOT + shader s_spot + m_texgen_J/m_shadow/m_lmap = matematica de CONE aplicada a luz ESFERICA. Log de estado GL nao mede constantes/shader.
- Regra nova: proxy de grep nunca fecha hipotese sozinho; sempre ler corpo por baixo (#if 0, guards, criacao real).
- Proximo passo: experimento de falsificacao binario via force_point_path (forca OMNIPART p/ point-style atras de gate). Este bloco so VALIDA se o diff velho aplica no source atual.
- DECISION=NEEDS_REGEN
- color=255 (F2) permanece SEPARADO; nao misturar.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco FORCE-PP-V2-BUILD-SAFE (20270101_223142)

- Foco: iluminacao dinamica em interiores (Camada2 pos-accum).
- CORRECAO: bloco anterior deu V2_READY (whitelist 11/1 limpa) mas o append do master plan quebrou por citacao (EOF linha 213); artefatos de validacao estavam OK, registro nao. Este bloco refaz tudo limpo.
- WARN <stdio> tratado: #include <stdio.h> adicionado sempre (header-guarded => no-op se ja presente, corrige se faltar; dependencia de compilacao do gate, nao render state).
- PENDENCIA OCULTA tratada: probe de c14_force_standard_point_shader (existencia + primeira linha vs linha da condicao). Linha c14 incluida SOMENTE se em escopo antes da condicao; senao omitida e experimento testa reroteamento puro pela condicao.
- Probe: stdio_direct=0
0 stdio_symbols=0
0 cond_line=183 c14_count=6 c14_first=26 C14_INCLUDED=1
- V2 regenerado: patch -F0 rc=0; git apply --check rc=0; rej=0; remocoes=1; adicoes=12 (esperado 12); zero render state; include/gate/cond/c14 unicos.
- Sem gate (arquivo ausente) => comportamento identico ao base; v2 nao muda render de luz normal.
- DECISION=V2_READY_BUILD_SAFE
- Se V2_READY_BUILD_SAFE: proximo = AUTORIZO_FALSIFICACAO (aplicar+commit+push+build+sessao com force_omni_point_path.txt + render_diag.txt). Pergunta binaria: sala acende com OMNIPART->point-style?
- Nuance: nao-acender nao refuta B isoladamente; pode indicar near quebrado (R1/blend) ou c14 essencial. Investigar em seguida.
- color=255 (F2) permanece SEPARADO; nao misturar.
- Nenhum source real alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco FALSIFICACAO-FORCE-PP-APPLIED-V2 (20270101_224309)

- Foco: iluminacao dinamica em interiores (Camada2 pos-accum).
- Autorizacao: AUTORIZO_FALSIFICACAO (token do usuario).
- CORRECAO DE AUDITOR: bloco anterior deu FAIL_AFTER_APPLY por FALSO POSITIVO. A check usava substring generica g_omni_=10, mas o gate introduz g_omni_force_point_path/_checked (+7 ocorrencias) -> 17. Os 5 contadores reais NAO foram tocados. Auditor corrigido: soma dos 5 nomes exatos (1 def + 1 inc cada = 10), sem colisao com o gate.
- V2 NAO regenerado: mesmo diff ja validado reaproveitado (whitelist 12/1 limpa, zero render state, tokens corretos). Bug era da heuristica, nao do patch.
- Acao: aplicar dlgfix2_omni_force_point_path_v2.diff (gate fopen + include stdio + c14-forcar + condicao ||gate).
- Escopo: falsificacao binaria; SEM o arquivo-gate o comportamento e identico ao base (||false e c14 nao dispara).
- Backup: /data/data/com.termux/files/home/xray-16/src/Layers/xrRender_R2/r3_rendertarget_accum_spot.cpp.pre_falsif_v2_20270101_224308.bak
- Revalidacao real: logs inalterados (6/6, near 1/1/1, far 1/1/1); instr_sum=10 (nomes exatos); tokens falsif unicos (include/gate/cond/c14=1/1/1/1; cond_original=0).
- Auditoria backup->real: 1 remocao (=condicao, intencional) + 12 adicoes whitelist; zero violacao; zero render state; delta +12 linhas.
- Proximo: VOCE despacha workflow Android na branch (Run workflow; NAO executar novamente) => run #236 no novo commit.
- Sessao: touch /sdcard/XRay/force_omni_point_path.txt E /sdcard/XRay/render_diag.txt ANTES de abrir; mesmo interior; 30-60s; fechar; reducer.
- Sanity esperada com gate ON: near tokens > 0 e far tokens = 0 (far guardado por !c16_use_point_path_near_omni, que vira true).
- Leitura binaria: ACENDE => B confirmada (matematica de cone em luz esferica). NAO ACENDE => point-style tb quebrado no GL (R1/blend) ou c14 essencial; medir near.
- color=255 (F2) permanece SEPARADO; nao misturar.

## Bloco INCLUDE-ORDER-PROBE-RESOLVED (20270101_225049)

- Foco: iluminacao dinamica em interiores (Camada2 pos-accum).
- Probe de ordem de include deu VERDICT=SAFE mas por RAZAO CIRCULAR: PRECEDENT_COUNT=1 era o proprio arquivo patcheado (stdio.h linha 1 = meu patch). Descartado como precedente.
- Razao VALIDA e independente: PCH_FORCE_STDFX=1 (target_precompile_headers em xrRender_GL:432 e xrRenderPC_R4:47) injeta stdafx.h via -include ANTES do texto do TU -> posicao textual de stdio.h irrelevante.
- Reforco: stdio.h e auto-contido; FILE/fopen/fclose independem de macros do stdafx. Mesmo sem PCH, stdio.h antes de stdafx.h nunca da erro de compilacao (no max warning nao-suprimido).
- DECISAO: despachar Android #236 no commit 4dffe8e3f SEM realocar include. Seguro em cenario com/sem PCH.
- CONTINGENCIA documentada (nao achismo): se build falhar com assinatura de ordem/include (stdafx/C100/cascade de simbolos indefinidos no topo), realocar #include <stdio.h> para depois de stdafx.h (1 linha, logica identica) e re-disparar.
- Regra nova travada: precedente auto-infligido (o proprio patch) NUNCA conta como precedente; checar PCH + auto-contencao do header.
- color=255 (F2) permanece SEPARADO; nao misturar.
- Nenhum source alterado, nenhum build/commit/push, nenhum jogo aberto neste bloco.

## Bloco GATE-NAO-E-TIMING-E-MECANISMO (20270101_235333)

- Foco: iluminacao dinamica em interiores (Camada2 pos-accum).
- Sessao #236 (gate fresco ANTES do launch, log novo 23:48, 75681 linhas): far=2856 (!=0) MESMO com arquivo presente. TIMING DO USUARIO REFUTADO POR DADO.
- Contradicao real: MESMO path /sdcard/XRay/, MESMO processo: render_diag FUNCIONA (log emitido), force NAO (far!=0). Diferenca = MECANISMO DE LEITURA dos dois gates, nao storage nem protocolo.
- Hipoteses vivas: A) force static 1x congela false no 1o accum_spot (render_diag checado por frame); B) force absoluto vs render_diag relativo (scoped storage no native); C) permissao native vs launcher Java.
- Proximo passo: bloco read-only XR_DIAG_MECHANISM_DIFF (grep render_diag vs force vs /sdcard/XRay). Decide A/B/C. Em A/B conserto = 1 linha + rebuild final; em C conserto = canal do launcher, zero fopen C++.
- Pendencias enfileiradas (nao misturar): (1) GL_INVALID_ENUM err=0x500 36x (re-medir com separador na proxima sessao util); (2) awk bloco D do reducer (func reservado) -> corrigir junto com o gate.
- Build #236 NAO desperdicada: confirmou include stdio linha 1 compila limpo no NDK; confirmou estado GL do point-style (near) CORRETO (cull 0x405/0x404, depth LEQUAL, color 0000, blend 0) = suporte indireto forte a B; pescou GL_INVALID_ENUM.
- color=255 (F2) permanece SEPARADO; nao misturar.
- Nenhum source alterado, nenhum build/commit/push, nenhuma sessao neste bloco.

## Bloco GATE-PATH-FIX-V2-READY (20270102_000138)

- Foco: iluminacao dinamica em interiores (Camada2 pos-accum).
- Falha do bloco anterior = BUG DO GERADOR (awk sub(o,n) usou o como regex; FILE* -> * virou quantificador; nao casou; diff vazio). Conceito intacto. Source real NAO tocado (HEAD 4dffe8e3f limpo).
- Correcao: comparacao string (t==o) + impressao indent+NEW; sem sub() regex. Defesa em profundidade: gate fix_lines>0, candidate new=1/old=0.
- Dado Termux reforca conserto: /sdcard -> /storage/self/primary; readlink /sdcard = /storage/emulated/0; force_via_storage EXISTE. Falha e especifica do namespace do app (render_diag /storage funciona, force /sdcard nao).
- Conserto: alinhar fopen do force com o do render_diag (/storage/emulated/0/...rb). 1 linha, delta 0.
- FIX v2 gerado/validado (read-only): whitelist 1/1, delta 0, zero render state, patch -F0 rc=0, git apply --check rc=0, rej=0, fix_lines=11.
- DECISION=FIX_READY
- Se FIX_READY: proximo = AUTORIZO_GATE_PATH_FIX (aplicar+commit+push+build #237+sessao). Esperado far=0.
- Contingencia se far>0 mesmo com /storage: fallback ler ambos caminhos (1 linha extra) OU canal do launcher (launcher Java ja ve /sdcard/XRay/).
- Pendencias enfileiradas (nao misturar): (1) GL_INVALID_ENUM err=0x500 36x (re-medir com separador na proxima sessao util); (2) awk bloco D do reducer (func reservado).
- Regra travada: sub() em awk com padrao contendo metacaracteres NUNCA e seguro p/ troca literal; usar igualdade de string + concat. E gate de diff vazio.
- color=255 (F2) permanece SEPARADO; nao misturar.
- Nenhum source real alterado, nenhum build/commit/push, nenhuma sessao neste bloco.

## Bloco REDUCER-CORRIGIDO-D-E (20270102_000607)

- Foco: iluminacao dinamica em interiores (Camada2 pos-accum).
- Pendencia escondida resolvida ANTES do apply: reducer persistido tinha 2 defeitos que morderiam na sessao critica (a unica que fecha a causa).
- (1) Bloco D: "func" reservado no awk -> syntax error; trocado por "sfunc". Sem isso, perdemos a tabela de stencil do near (critica se prints ficarem escuros).
- (2) Bloco E: contagem de err por substring "err=0x=" casava "err=0x0" (falso alarme 8231); agora separa err=0x0 de err nao-zero e amostra linhas com pt localizador (os 36 GL_INVALID_ENUM/err=0x500).
- Bloco B reforado: criterio deterministico far=0 + near>0 = gate engatado; far>0 = GATE_NOT_APPLIED (protocolo, nao causa).
- Reducer repersistido em omni_far_session_reducer.sh (read-only; nenhum source alterado, nenhum build/commit/push, nenhuma sessao).
- color=255 (F2) permanece SEPARADO; nao misturar.

## Bloco GATE-PATH-FIX-APPLIED (20270102_001057)

- Foco: iluminacao dinamica em interiores (Camada2 pos-accum).
- Autorizacao: AUTORIZO_GATE_PATH_FIX (token do usuario).
- Acao: aplicar dlgfix2_omni_gate_path_fix_v2.diff (troca 1 linha: fopen /sdcard "r" -> /storage/emulated/0 "rb").
- Causa travada: mesmo instante/processo, render_diag (/storage) funciona, force (/sdcard) nao; unica diferenca = prefixo. /sdcard nao resolve no mount namespace do app native.
- Backup: /data/data/com.termux/files/home/xray-16/src/Layers/xrRender_R2/r3_rendertarget_accum_spot.cpp.pre_gatepathfix_20270102_001056.bak
- Revalidacao real: logs inalterados (6/6, near 1/1/1, far 1/1/1); instr_sum=10 (nomes exatos); gate_substr=7 (logica do gate intacta); old_fopen=0 new_fopen=1; inc/c14/cmod=1, cold=0.
- Auditoria backup->real: 1 remocao (=fopen /sdcard) + 1 adicao (=fopen /storage); zero violacao; zero render state; delta 0 linhas.
- Proximo: VOCE despacha workflow Android na branch (Run workflow; NAO executar novamente) => run #237 no novo commit.
- Sessao: touch /storage/emulated/0/XRay/force_omni_point_path.txt E render_diag.txt ANTES do launch; mesmo interior; 30-60s; fechar; reducer corrigido (far=0 esperado).
- Leitura binaria: far=0 + prints ILUMINADOS => B CONFIRMADA. far=0 + ESCUROS => point-style tb quebrado (medir near, blocos C/D/E). far>0 MESMO com /storage => fallback ler ambos caminhos OU canal do launcher.
- color=255 (F2) permanece SEPARADO; nao misturar.
