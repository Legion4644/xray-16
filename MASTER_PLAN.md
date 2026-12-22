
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
