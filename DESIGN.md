# MCM Auto Translator: design

Ideia do autor de 12/12/2026, desenhada na conversa "Ideias de mod". Ainda não há código.

## Para que serve

O jogador joga o Skyrim SE em português, russo, japonês, chinês, espanhol, coreano ou inglês, mas os MCMs de muitos mods vêm em outra língua, quase sempre em inglês. O MCM Auto Translator traduz **só os MCMs** para a língua em que o jogo está, sozinho, uma vez, sem o jogador fazer nada.

O autor: "o jogador quer o mcm no mesmo idioma que joga o restante do jogo".

## Metas

- Traduzir automaticamente os textos de todo MCM instalado (SkyUI e MCM Helper) para a língua do jogo.
- A tradução é feita **uma vez** e gravada. Depois o mod só lê o que gravou. Quando um mod novo é instalado, traduz só os textos novos.
- Línguas: inglês, português do Brasil, russo, japonês, chinês simplificado, espanhol e coreano (os dois últimos na 1.1.0).
- Funcionar sem internet e sem conta ou chave de nenhum serviço.

## Não é meta

- Traduzir itens, diálogos, livros, nomes, plugins (ESP) ou qualquer coisa fora do MCM.
- Ter MCM próprio ou opções. O autor: "sem menu, é um mod autoexplicativo e não vejo necessidade de ter um menu com opções de nada".
- Escolher a língua: ela vem do próprio jogo.

## Seria um fracasso mesmo funcionando

- **O jogo demorar mais para abrir ou carregar.** Foi o que o autor disse que mais incomodaria ("jogo demorar mais"). Nada pode bloquear o menu principal, o carregamento do save ou o jogo em andamento.
- Estragar um MCM: mudar o que o mod grava, quebrar uma opção ou alterar os arquivos dos outros mods.

## Decisões do autor

| Assunto | Decisão |
| --- | --- |
| Nome | **MCM Auto Translator** |
| Distribuição | **Um arquivo por língua** na página do Nexus, em vez de um FOMOD com todas |
| MCM parcialmente traduzido pelo autor do mod | **Traduzir o que resta**: o que o autor já traduziu fica; só o que ficou na língua original é traduzido |
| Primeira tradução terminada | **Aviso na tela** |
| Menu próprio | **Nenhum** |
| Quando traduzir | Na entrada do jogo, em segundo plano, uma vez só (ideia do próprio autor) |
| Quando a primeira tradução roda (12/12) | **Só no menu principal e com o jogo pausado**; continua de onde parou nas próximas sessões. Nunca durante o jogo |
| Português sair com cara de Portugal (12/12) | **Lista fixa de troca PT-PT→BR** aplicada depois da tradução (ecrã→tela, utilizador→usuário, ficheiro→arquivo etc.), mantendo o modelo pequeno |

## Como funciona

### 1. Língua de destino
**Escolha minha (12/12, depois da revisão):** a língua vem do **arquivo baixado** (cada um dos 5 arquivos traz a sua), não do `sLanguage`. Motivos:
- O Skyrim SE não tem português oficial. Quem joga em PT-BR usa tradução da comunidade com `sLanguage=ENGLISH`; o jogo do próprio autor está assim.
- O chinês oficial do jogo é o tradicional, e o pedido é o simplificado ("chinês (comum)").

O `sLanguage` só serve de aviso: se ele for de uma língua oficial diferente da do arquivo (ex.: arquivo russo com o jogo em `JAPANESE`), o log avisa.

**Como saber que um texto já está traduzido (escolha minha):** os pacotes de tradução PT-BR costumam escrever português dentro do próprio `<Mod>_ENGLISH.txt`. Por isso a decisão é feita **frase a frase**, com um detector de língua leve:
- só é traduzida a frase detectada como inglês;
- frase curta demais, ambígua, ou só com número ou símbolo fica como está.

Na dúvida, não traduz: deixar um texto sem tradução é melhor do que estragar uma tradução feita por gente.

**Língua de origem (escolha minha):** só textos em **inglês** são traduzidos (inglês para PT-BR, russo, japonês, chinês, espanhol e coreano). No arquivo de inglês, a origem é russo, chinês e coreano (coreano na 1.1.0), as línguas mais comuns de mods não ingleses. Um MCM em chinês para quem joga em português fica como está, porque passar pelo inglês dobraria o tempo e o tamanho do arquivo.

### 2. Juntar os textos (sem mexer nos mods)
Na entrada do jogo, numa thread própria, a DLL lê:
1. **Arquivos de tradução do SkyUI e do MCM Helper** (`Interface/Translations/<Mod>_<LÍNGUA>.txt`, chaves `$NOME`). Uma chave que já existe na língua do jogo fica como está; uma chave que só existe em outra língua (normalmente `_ENGLISH`) entra na fila.
2. **Textos escritos direto nos scripts de MCM** (`.pex` de scripts que estendem `SKI_ConfigBase`, soltos ou dentro de BSA): os textos da tabela de strings do script. Muitos mods passam o texto do menu direto, como em `AddToggleOption("Enable loot")`, sem chave de tradução.
3. **`config.json` do MCM Helper** (`MCM/Config/<Mod>/config.json`): os textos e chaves dos menus.

Filtro dos textos de script: a tabela de strings do `.pex` também tem nomes de variáveis, chaves do StorageUtil, nomes de arquivo, nomes de eventos etc. Só entram na fila textos com cara de texto de menu (com letras e espaços, sem cara de identificador ou caminho). O critério exato fica com quem construir, mas errar para o lado de traduzir de menos é melhor do que traduzir um nome interno: a troca é feita só no que vai para a tela (item 4), então um texto interno traduzido por engano não muda o comportamento do mod, mas desperdiça tempo.

### 3. Traduzir no próprio PC
- Tradutor local, sem internet: **Bergamot** (o tradutor do Firefox, C++, roda no processador), com um modelo por par de línguas (cerca de 20 a 40 MB cada; tamanho e licença a conferir).
- Pares necessários: inglês para português, russo, japonês e chinês. Para o jogador que joga em inglês, os pares de outras línguas para o inglês, pelo menos russo e chinês para o inglês, que são as línguas comuns de mods não ingleses (a conferir quais existem).
- Roda com prioridade baixa e no máximo 1 ou 2 núcleos (escolha minha), e **só no menu principal ou com o jogo pausado** (decisão do autor, 12/12). Ao voltar ao jogo, pausa; o progresso é gravado aos poucos e a próxima sessão continua de onde parou.
- No arquivo PT-BR, uma lista fixa troca palavras típicas de Portugal pelas do Brasil depois da tradução (decisão do autor, 12/12).
- Resultado gravado num arquivo de cache por língua em `Data/SKSE/Plugins/MCMAutoTranslator/`, com o texto de origem, a tradução e o mod de origem. Da segunda vez em diante só esse arquivo é lido.
- Um **arquivo de correções** editável pelo jogador vence a tradução automática (escolha minha: frases curtas traduzidas sem contexto erram às vezes).

### 4. Trocar na tela
- Quando um MCM mostra um texto, a DLL troca pelo traduzido, se houver. O texto nunca é trocado no que o mod grava ou compara; só no que vai para o menu.
- O que não estiver traduzido ainda aparece como está. Se o jogador abrir um MCM antes de a primeira tradução terminar, ele vê o menu na língua original e traduzido na próxima vez.
- Onde interceptar fica para quem construir (ver "Fica para quem construir").

### 5. Aviso
Ao terminar a primeira tradução, um aviso curto na tela, na língua do jogo, por exemplo "MCMs traduzidos: 37 mods". Mods novos traduzidos depois geram o mesmo aviso com o novo número. O detalhe vai para o log `MCMAutoTranslator.log`.

## Na página do Nexus

- 5 arquivos principais, um por língua. Cada um traz a DLL e o modelo daquela língua (escolha minha: o jogador baixa um arquivo e pronto, sem "principal + opcional").
- Requisitos: SKSE, Address Library, SkyUI (ou o MCM Helper para os mods que usam).
- Versões do jogo: como no FAI, a descrição diz em qual versão foi testado.

## Restrições

- DLL SKSE em C++ com CommonLibSSE-NG, como no FAI (escolha minha). A licença GPL da CommonLibSSE-NG obriga a publicar o código no GitHub, como nos outros mods do autor.
- Nenhum arquivo de outro mod é alterado. Remover o MCM Auto Translator volta tudo ao original.
- Texto de aviso curto, até cerca de 50 caracteres, uma frase (regra dos mods do autor).
- Nenhum texto do mod diz que copia outro mod.

## Fica para quem construir

- **Onde interceptar o texto do MCM.** Candidatos:
  - as chamadas do script do SkyUI à interface (`UI.InvokeString*` / `SetOptionStrings` no `SKI_ConfigBase`);
  - a camada do Scaleform no menu de configuração;
  - ou o tradutor de strings do jogo (`$CHAVE`).
  Escolher o que pega os três tipos de texto com menos risco.
- O critério para separar texto de menu de nome interno nos `.pex`.
- O formato do cache e do arquivo de correções.
- Como saber que um texto já está na língua do jogo (detecção de língua simples ou comparação com o arquivo da língua).
- Como ler `.pex` dentro de BSA.

## A conferir antes de começar

- **Conferido em 12/12** (repositórios mozilla/translations, firefox-translations-models, browsermt/bergamot-translator e o registro `models.json` da Mozilla):
  - Licença: modelos e bergamot-translator em **MPL 2.0**. Permite redistribuir; exige manter os avisos de licença e indicar onde está o código-fonte.
  - Pares que existem em versão "Release" do Firefox: en→pt, en→ru, en→ja, en→zh (e en→zh_hant), ru→en, ja→en, zh→en, pt→en.
  - Português: o código é só `pt`, sem variante. A configuração de treino (`configs/retrain_hr/en-pt.yml` e `configs/autogenerated/en-pt.yml` no mozilla/translations) usa só corpora OPUS com código `pt`, **nunca `pt_br`**. A mistura é: OpenSubtitles `pt` (68,6 mi de frases, no OPUS é o lado de Portugal, já que o brasileiro é `pt_br`); muito material da UE (DGT, Europarl, JRC, EUbookshop, ELRC, todos de Portugal); textos da web sem variante definida (NLLB 174 mi, ParaCrawl 85 mi, CCAligned); e pouco do Brasil (SciELO, CAPES). **Conclusão (12/12, confiança média): a saída é mista, puxando para Portugal em palavras de interface**. A lista de troca PT-PT→BR é necessária; o teste com frases de MCM confirma.
  - Chinês: `zh` parece ser o simplificado (há um `zh_hant` separado), não confirmado.
  - Tamanho do modelo (sem vocabulário e shortlist): ~32 MB nos pares ocidentais, ~44 MB em japonês e chinês (variante base-memory).
  - O bergamot-translator é biblioteca C++ nativa, mas a documentação só mostra build com `make`; **build no Windows/MSVC não confirmado**.
- **Alternativas ao Bergamot (pesquisa de 12/12):**
  - **OPUS-MT (Helsinki) + CTranslate2:** o `opus-mt-tc-big-en-pt` tem PT-BR de verdade (token `>>pob<<`); russo pelo `en-zle`; não achei en→ja nem en→zh "tc-big" (os antigos são fracos). Licença CC-BY 4.0. Motor C++ com Windows, int8. Modelo transformer-big, bem maior e mais lento que os do Firefox.
  - **TranslateGemma 4B (Google, jan/2026) via llama.cpp:** melhor qualidade, aceita contexto ("opção de menu de mod do Skyrim, português do Brasil") e glossário. ~2,5 GB por arquivo e dezenas de vezes mais lento. Termos do Gemma permitem redistribuir com condições (licença exata do TranslateGemma a conferir).
  - **Hy-MT1.5 / Hy-MT2 1.8B (Tencent):** bom e pequeno para LLM (~0,5–1 GB), mas a licença exclui União Europeia, Reino Unido e Coreia do Sul. **Descartado** para o Nexus.
  - **Sugestão (12/12): manter o Bergamot.** Nenhuma alternativa é mais rápida; as melhores em qualidade custam muito em tempo e tamanho, que é o que o autor mais quer evitar. Plano B para o PT-BR, se a lista de troca não bastar: só o arquivo PT-BR usar OPUS-MT `>>pob<<`.
- Se o Bergamot compila e roda dentro de uma DLL SKSE (dependências, tamanho final).
- Quanto tempo leva traduzir uma lista grande de MCMs (a lista do perfil Default do autor serve de teste).
- Mods parecidos (pesquisa de 12/12): o SSE Auto Translator e o xTranslator traduzem plugins ou um mod de cada vez, como ferramenta de quem publica tradução. Nenhum traduz todo MCM sozinho dentro do jogo.

## Arquitetura adotada (15/12/2026)

Substitui o que as seções acima diziam sobre ganchos no motor.

- **Sem gancho no jogo.** Quando o diário abre, o plugin embrulha funções do próprio painel do SkyUI (`_root.ConfigPanelFader.configPanel`) com um `GFxFunctionHandler` em C++: `setPageNames`, `setOptionTextBuffer`, `setOptionStrValueBuffer`, `setInfoText`, `setTitleText`, `setMenuDialogOptions`, `showMessageDialog`, `invalidateOptionData` (valor do `optionCursor`) e `setModNames` (para saber os nomes de mod e nunca traduzi-los; desde a 1.7, se `TranslateModNames=1`, traduz e reordena a lista).
- **Dois plugins.** `MCMAutoTranslator.dll` (SKSE) e `mcmat_translator.dll` (motor Bergamot, API em C, carregado só quando há o que traduzir). Separados para não misturar as bibliotecas dos dois.
- **Duas fontes de texto.** (1) Leitura prévia: scripts `.pex` que descendem de `SKI_ConfigBase` (soltos e em BSA), `MCM/Config/*/config.json` e arquivos de tradução em inglês quando falta o da língua do jogo. (2) Aprendizado na tela: texto desconhecido visto num MCM entra na fila; texto com número não é aprendido.
- **Quando traduz.** Uma thread em prioridade ociosa, só com o menu principal aberto ou o jogo pausado (nunca em tela de carregamento). Lotes de 12. Modelo sai da memória após 1 minuto parado.
- **Onde guarda.** `Documentos\My Games\Skyrim Special Edition\SKSE\MCMAutoTranslator\` (`cache_`, `keys_`, `pending_`, `corrections_` + código da língua). Fora da pasta do mod para o Vortex não acusar mudança externa.
- **Língua de destino.** Vem do `MCMAutoTranslator.ini` do pacote baixado (`Language=PTBR|RUSSIAN|JAPANESE|CHINESE|SPANISH|KOREAN|ITALIAN|ENGLISH`), não do `sLanguage`.
- **Pastas.** `native/` (plugin), `translator/` (motor), `models/` (modelos por par), `arte/`, `nexus/` (textos), `tools/` (build e pacote), `dist/` (zips).

## 1.1.0 (16/12)

- Pacotes novos: espanhol (`en-es`) e coreano (`en-ko`); o pacote inglês também lê coreano (`ko-en`).
- Para todos os idiomas, menos o português: texto com cara de português ou espanhol (`Tally::latinHits`, cada palavra contada uma vez, sem "tempo" e "valor", sem a palavra antes de "-letra" como em "de-equip") não vai para um modelo de inglês. O caminho do português é o mesmo da 1.0.0 (fila e cache iguais no teste offline).
- Espanhol e coreano fixam no `corrections.txt` também os rótulos que ficam iguais ("General").
- O pacote inglês relê os mods uma vez ao atualizar (sufixo `-r5k`) para pegar os menus em coreano; os outros mantêm `-r5`.
- Publicado pela API com `tools/nexus_update.py` (envia tudo, publica, troca a descrição no fim; multipart acima de 100 MiB).

## 1.2.0 (16/12)

- Pacote novo: italiano (`en-it`, modelo do Firefox Translations, 31561787 bytes; INI `Language=ITALIAN`; arquivos `*_it`).
- Só para o italiano: palavras italianas (`ItalianWords`, contadas em `Tally::italianHits` só quando a palavra não está nas listas de português e espanhol) entram junto com `latinHits`, para um pacote de tradução italiano escrito nos arquivos em inglês não passar pelo modelo. Os outros idiomas não usam `italianHits`: fila e cache de espanhol e português iguais à 1.1.0 no teste offline.
- O italiano também fixa no `corrections.txt` os rótulos que ficam iguais ("No").
- `it-en` (menus italianos no pacote inglês) ficou de fora: menus de mod em italiano são raros e o italiano divide o alfabeto com o inglês.

## 1.3.0 (16/12)

Pedido do autor (16/12): um mod só em coreano precisa aparecer em português, e o mesmo para todas as línguas, num arquivo só.

- Todo pacote lê as 8 línguas e escreve na sua. O inglês vai direto (`en-xx`), como antes; as outras passam pelo inglês: `ko-en+en-pt` (dois modelos em sequência, `Pipeline.cpp`). O pacote inglês usa só `xx-en`.
- Cada pacote leva `en-xx` mais os 7 modelos `xx-en` (ru, zh, ko, ja, es, pt, it, menos a própria língua): ~220 MB por zip. No máximo 3 modelos carregados ao mesmo tempo (`Engine.cpp`, sai o usado há mais tempo).
- `PickModel`: primeiro a decisão da 1.2, sem mudança (`PickFromEnglish`); só o que ela deixa de lado vai para `SourceLanguage`. Escrita: kana = japonês; hangul = coreano; cirílico = russo; só ideogramas = chinês ou japonês pelos caracteres que só uma das duas escreve (这 们 设 x 関 戦 図), depois pela página. Latim: português, espanhol ou italiano pelas palavras de uma lista só (`ptOnly`/`esOnly`/`itOnly`) e por ã õ / ñ ¿ ¡; empate ou dúvida = fica como está. A língua do jogador fica como está.
- Revisão 1 (16/12): glossário cruzado não pode trocar texto que já está na língua do pacote (Salvar/Guardar, 魔法/体力): fica fora a chave que é rótulo da própria coluna, que aponta para destinos diferentes, ou que é latim→latim / CJK→CJK sem letra exclusiva da origem (ñ, ã õ; kana ou forma japonesa; forma simplificada). Detecção latina: nunca uma palavra só; palavras de fato comuns às três línguas não votam; vitória por 2 sinais (palavra exclusiva ou ã õ ç ê â ô / ñ ¿ ¡ / è ì ò ù); qualquer sinal da língua do jogador = fica como está. Regra de contexto só com 3+ palavras e nunca para o inglês. Chinês tradicional fica como está (o modelo lê só simplificado); ・ e ー não contam como kana. GameTermsPt olha o passo em inglês da rota.
- Revisão 2: pacote japonês ou chinês nunca decide ideograma sem marca pela página (fica como está). Ponto final que o modelo põe num rótulo sem ponto sai; resposta do 1º passo ainda na escrita de origem (eco) não vai ao 2º passo.
- Revisão 3: resposta só de pontuação vira "fica como está"; "Anterior" fora da lista cruzada (é palavra inglesa).
- Revisão 4: kana com forma simplificada ("显示の伤害") não é japonês: fica como está. Eco também nas rotas novas de um passo (ja/es/pt/it-en). `Store::Take` pula os textos de outro modelo em vez de parar: os lotes en-xx voltam a ser os da 1.2 (a redação do modelo depende do lote; sem isso 3 a 9 textos por língua saíam diferentes numa instalação nova) e some a lentidão de menu com línguas alternadas.
- Revisão 5: pacote chinês precisa de 2 kana para chamar de japonês ("魔法の力" fica como está).
- Exceção aceita à regra "nada muda para o que a 1.2 fazia": rótulos de uma palavra de outra língua que a 1.2 mandava ao modelo (ex.: "Aplicar" no pacote russo, que a 1.2 tratava como inglês; 설정 no pacote inglês) agora vêm da lista cruzada, que ganha do cache. Também: resposta só de pontuação ("ㅋㅋㅋ" -> ". . .", que a 1.2 guardava) agora fica como está. É correção, não perda.
- Regra de uma palavra do `Pipeline` também para origem russa (sem espaço) e CJK (até 4 caracteres); antes só alfabeto latino (texto russo ou CJK não tem palavras contadas: ver acima).
- `corrections.txt`: depois das linhas do inglês (iguais à 1.2), os rótulos das outras línguas vão direto para a língua do pacote, sem passar pelo inglês. Fora: rótulo que também é palavra inglesa ("Ore", "Base", "Valor"...) e rótulo cujo destino é igual ao inglês ("Normal"), porque todo valor do arquivo conta como saída nossa e nunca é traduzido.
- Sufixo do fingerprint `-r6` para todos: relê os mods uma vez para pegar os menus nas outras línguas.
- Teste offline (mesma Data, programa de teste da 1.2 compilado do código publicado x 1.3): português, espanhol, italiano e inglês sem nenhum texto perdido ou com modelo trocado; o novo são os textos em português do FAE/FAI e outros (pt-en, pt-en+en-xx). Menu falso com as 8 línguas: cada pacote deixa a própria e traduz as outras.

## 1.4.0 (19/12)

Pedido do autor (19/12): "comece o trabalho de incluir alemão" (próximo passo escolhido entre alemão, francês e polonês).

- Pacote novo "German" (`Language=GERMAN`, código `de`): `en-de` + os 8 modelos `xx-en`. Todos os outros pacotes ganham `de-en` (9 línguas lidas por todos; ~235 a 255 MB por zip). Modelos Firefox Translations `en-de` e `de-en` (base-memory, status Release, 31561787 bytes cada).
- Detecção: lista `GermanWords` (formas dobradas: "für" = "fur"; fora palavras que também são inglesas ou de outra língua: die, den, was, will, also, taste, laden, standard, gold, so, im, an, fur, uber, des, magie, stufe). `germanHits` conta só palavras de nenhuma das outras três listas; `deOnly`, `deMarks` (ä ö ß) e `deU` (ü, só conta para a vitória do alemão, e só com pelo menos uma palavra alemã: o espanhol e o português antigo também escrevem); ä ö ß também só contam ao lado de uma palavra alemã (Björn, Ragnarök são nomes). "das", "um" (lista portuguesa) e "alle" (italiana) passam para o lado alemão só na hora de pesar o alemão são contagens à parte, então `ptOnly`/`esOnly`/`itOnly` ficam exatamente como na 1.3. ß passa a ser letra (dobra para "s").
- `PickFromEnglish` (caminho inglês): duas palavras só alemãs (ou uma, num texto de uma palavra) e menos da metade disso em palavras inglesas = não é inglês, para qualquer pacote. A página alemã conta no contexto de todos menos o português. No pacote alemão (novo, nada a manter) contam também as listas italiana e alemã.
- `LatinLanguage`: o alemão entra na vitória por 2 sinais. A checagem "palavra da língua do jogador" cede quando o alemão ganha claramente ("alle" é italiano também).
- Glossário: coluna `de`; o pacote alemão também fixa rótulos iguais ("Normal"), como es/ko/it. Fora da lista cruzada: links, alle, laden, leer, dialog, standard, an, taste, magie, stufe, ja, inventar, aus, modus (palavras inglesas ou de outra língua); "Volumen" (espanhol) só fica fora da coluna alemã, para os outros pacotes manterem a linha da 1.3. "für"/"über" com ü contam como duas palavras alemãs (nenhuma outra língua as escreve). No pacote alemão, uma linha em que o português/italiano só ganharia por das/um/alle e não tem outra palavra latina de lista, ou que tem ä ö ß (ou ü com palavra alemã) e não ganharia sem das/um/alle, fica como está ("Senkt das Tempo um 50%"); medido nos 67 MCMs: nenhuma frase portuguesa perdida. (Uma rede mais larga foi testada antes e descartada: deixava 6 frases reais em português sem tradução.) rótulo inglês que também é palavra alemã ("Profile") não entra na coluna alemã. Uma palavra alemã sozinha nunca decide fora do pacote alemão (`GermanWeight`: só conta com 2 ou mais; contra pt/es/it o alemão precisa de 2 palavras próprias fora do pacote alemão; para ganhar, 2 palavras próprias, ou "für"/"über" numa linha cujo único sinal de outra língua seja das/um/alle; no pacote alemão basta 1), porque várias são palavras de outra língua ou nomes ("se der", "bei tempi", "MIT license"); No recurso à página (linha sem palavra de lista), fora do pacote alemão, a página segue exatamente a regra da 1.3 (o alemão só decide uma página que a 1.3 deixaria em aberto, com 2 palavras alemãs e nenhum sinal da língua do jogador); "für" vale 1 para essa exigência de 2 palavras. (O contexto do PickFromEnglish, que só deixa linhas ASCII como estão, continua contando a página alemã.) No pacote alemão, palavras curtas alemãs que também são inglesas ou de outra língua (von, pro, mit, bei, im, du, der, des, aus, modus e algumas outras; `deWeak`; "den" e "dir" ficaram fora: "Bandit Den", "Data dir"; na página só contam se ela tiver palavra alemã) contam contra a lista inglesa, para "Gold pro Level" não ir por en-de; nenhum outro pacote as lê ("am" ficou fora: "6AM"). O corte de "Übersetzung"/"auf Englisch" no fim da saída alemã não acontece quando o texto de origem fala de tradução ou de inglês em qualquer língua. "mit", "bei" e "der" saíram da lista; "der" (também português: "se der") só soma ao total alemão quando o alemão já tem palavras próprias. Rótulos ingleses que o alemão usa assim (Start, Update, Import, Export, Credits, Hotkey, Level, Mode, Reset, Toggle) não são fixados na coluna alemã. A coluna nova vem por último: as linhas que os outros pacotes já tinham não mudam de ordem.
- Fingerprint `-r7`: relê os mods uma vez.
- Teste offline (mesma Data, programa de teste da 1.3 compilado do código publicado 8c56dc0 x 1.4): nas 8 línguas antigas a fila sai idêntica (mesmo texto, mesmo modelo: 0 diferenças). Página alemã falsa: os 8 pacotes traduzem pelo `de-en`, o alemão deixa como está; inglês, italiano, russo, coreano, japonês e chinês no pacote alemão vão para `en-de`.

## 1.5.0 (19/12)

Pedido do autor (19/12): "Fazer francês" (depois de publicar a 1.4.0).

- Pacote novo "French" (`Language=FRENCH`, código `fr`): `en-fr` + os 9 modelos `xx-en`. Todos os outros pacotes ganham `fr-en` (10 línguas lidas por todos; ~255 a 275 MB por zip). Modelos Firefox Translations `en-fr` e `fr-en` (base-memory, status Release, 31561787 bytes cada).
- Regra principal: o francês é pesado PRIMEIRO, em função à parte; quando não ganha, a regra da 1.4 (`LatinLanguage14`, sem nenhuma mudança) decide como antes. Assim os 9 pacotes antigos só mudam numa linha com sinais claros de francês.
- Detecção: lista `FrenchWords` (formas dobradas: "dégâts" = "degats"; nenhuma palavra inglesa, de outra lista ou nome: pendant, encore, competence, touche(s), pour, plus, par, sur, le, la ficam fora; mais, deja, tres, les, une, jamais, celle, sante são de pt/es/it também; maximale/minimale são alemão e italiano; "temps" é inglês; niveau e armes são alemão, só contam como palavra curta; "des" e "je" (alemão: "Niveau des Spielers", "je nach") são fracos, só no pacote francês). `frenchHits` = palavras da lista; `frOnly` = lista + algumas curtas (les, pas, ces, qu, cet, ont, pour, chez, avant, nouveau, une, temps, niveau, armes, quand, recharger, nouvelle: só contam ao lado de uma palavra da lista; "Quand'è attivo" é italiano, "Recharger" inglês) + elisões (l', d', qu', n', j', s', c', lorsqu', jusqu' antes de letra ASCII ou de é ê â î ô, nunca è/à/á: "C'è" é italiano, "d'água" português; `frElision`); `frMarks` = î û ë ï, e œ ÿ (que continuam fora das letras, como na 1.4, para nada mudar nos outros pacotes); só contam ao lado de um sinal francês (Zoë, naïve); `frShared` = ç ê â ô è ù (contam para o francês tanto quanto para pt/it, então nunca decidem sozinhos); `frWeak` = du, et, il, elle, qui, est, sur, ses, des, je (só no pacote francês, contra a lista inglesa, e só com outro sinal francês; "le", "la", "au", "aux", "plus", "son", "par" ficaram fora: "LE" = Legendary Edition, "AU", "Plus").
- Fora do pacote francês, uma linha é francesa com 2 sinais franceses (`frOnly >= 2`), pelo menos 1 deles palavra da lista, inglês abaixo de 2x os sinais e vitória por 2 sobre pt/es/it/de. Uma linha com sinal francês e uma palavra compartilhada ("Vitesse de déplacement") numa página francesa também é francesa (todos os pacotes menos o francês, inclusive o inglês). Na página, a regra da 1.4 vem antes; o francês só decide uma página que ela deixa em aberto, com 3 palavras francesas em pelo menos 2 textos, menos palavras inglesas que francesas e nenhum sinal da língua do jogador (uma linha de agradecimento em francês não torna francesa uma página de créditos inglesa), e só para uma linha que tenha algum traço de francês (palavra, elisão, "du", ç ê è...: "Daedric War Axe" nunca vai por fr-en) (ç ê â ô è ù numa página francesa, ou numa linha com palavra da lista francesa, não contam como sinal português ou italiano; "L'arco è rotto" continua italiano). A página francesa NÃO entra no contexto do `PickFromEnglish` dos outros pacotes (uma página inglesa com 2 linhas francesas deixava "Iron Sword" sem tradução).
- `PickFromEnglish`, todos os pacotes: linha sem palavra inglesa numa página francesa não vai pelo caminho inglês (antes ru/ja/zh/ko mandavam "Taille du texte" por en-xx); a página decide depois.
- Elisões, palavras curtas e î ë ï û œ só contam sozinhas ao lado de uma palavra da lista (`FrenchSigns`): "L'inventario è pieno" (italiano) vai por it-en+en-fr no pacote francês, "Naïve mode" fica como nos outros pacotes.
- No pacote francês: linha com sinal de francês e pouco inglês é do jogador quando o francês ganha; de outra língua só quando ela ganha também do francês; senão fica como está.
- `PickFromEnglish`: duas palavras francesas (ou uma, num texto de uma palavra) com menos da metade disso em inglês, ou 1 palavra da lista + outro sinal francês com menos inglês que sinais = não é inglês, para qualquer pacote. No pacote francês contam também as listas italiana e alemã, palavras da lista francesa e letras próprias; elisões, palavras curtas e `frWeak` só ao lado de uma palavra da lista ("Recruit J'zargo", "Pour the potion" vão por en-fr), e a página francesa.
- Corte de "(Traduction)"/"en anglais" no fim da saída francesa; não acontece quando a origem fala de tradução ou de inglês em qualquer língua. Em todos os pacotes, origem com "anglais"/"traduction" guarda a saída inteira.
- Glossário: coluna `fr` por último (as linhas dos outros pacotes não mudam de ordem; cada corrections.txt da 1.4 é prefixo exato do da 1.5). O pacote francês fixa rótulos iguais ("Options"), como es/ko/it/de. "Main" (mão em francês) não entra na coluna francesa. Fora da lista cruzada: importer, exporter, charger, installer, or, son, divers, femme, aide, performances, pillage, sorts, non, vide, manuel, touche, touches, haut (pele em alemão), taille, temps, jamais, de base, infos; "Niveau" fica fora de todos os pacotes (palavra alemã); "Difficile" (italiano) agora vira "Difícil" em pt/es, mesmo sentido (palavras inglesas ou de outra língua com outro sentido); "Nombre" (número em francês), salir, varie, ferma, principale, sobre, cor só ficam fora da coluna francesa.
- Fingerprint `-r8`: relê os mods uma vez.
- Teste offline (mesma Data, programa de teste da 1.4 publicado x 1.5, zips publicados da 1.4): nos 9 pacotes antigos a fila sai idêntica (0 diferenças). A fila do francês é a do italiano mais "Main" e menos "Fuz Ro D'oh" (elisão: fica como está). Tradução completa no pacote francês: 4742 de 4754 em 58 s.

## 1.6.0 (20/12): arquivo opcional para páginas web (Prisma UI, Magelight UI, PRiSMA Redux)

Pedido do autor: "a ideia é cobrir ao máximo possível esses mods desse tipo dentro do mat, como arquivo adicional e opcional" e "encontre soluções sem minha ajuda, eu quero apenas o resultado alcançado".

- **Arquivo principal:** exporta `MCMAT_GetApi(1)` (`native/include/MCMAutoTranslatorAPI.h`, `src/Api.cpp`): `IsReady`, `Lookup` (= `store::Lookup` com aprendizado, como o texto visto num MCM) e `Queue` (= `store::QueueScanned`, um grupo por arquivo). Sem o opcional, nada muda. O evento `MCMAutoTranslator.Busy` (convivência com o SMAT) já estava no Worker.
- **Arquivo opcional** `MCMAutoTranslator_WebUI.dll`, um zip para todas as línguas, sem modelos: usa a língua, o cache, o glossário e o motor do principal. Sem o principal 1.6.0+, registra no log e não faz nada. **Requisito mínimo do principal: 1.6.0** (Etapa 4 da migração, 27/12: tabela Api1 igual à da 1.9.3 e do principal 2.0.0, sem `Route`; decisão C2, o Web UI continua na 1.6.0; `docs/testes-migracao/webui/`).
- **Prisma UI:** o objeto da API é único e a ordem das funções é fixa pelo `PrismaUI_API.h` (posição 0 = `CreateView`). No kPostLoad a posição 0 da tabela é trocada por uma função nossa (confere antes se a tabela pertence ao PrismaUI.dll). Cada página criada por qualquer mod: o retorno de DOM pronto do mod é chamado primeiro, depois registramos o ouvinte JS `matAutoTranslate` e mandamos o script pela própria API (`Invoke`). Os IDs do Prisma são aleatórios (NanoID), por isso a troca na criação.
- **Magelight UI:** IDs começam em 1 e sobem; qualquer plugin pode rodar script e registrar ouvinte em qualquer página (o próprio cabeçalho chama isso de modelo cooperativo). Muitas páginas vêm do manifest e são criadas pelo host, então não há chamada para interceptar: uma thread olha a cada 2 s os IDs até o maior visto + 24, registra o ouvinte e pergunta com `EvalJS` se o script está lá (uma pergunta por página por vez: página dormindo guarda uma, não uma pilha; com o script lá, pergunta cada vez menos, até a cada 10 s; sem resposta, nunca pergunta de novo: página que só carrega ao abrir guarda uma pergunta, não uma pilha na fila de 256 que é do mod dono). Se não está, a nossa thread manda com `InvokeJS` (a resposta chega na thread de eventos do mod dono, onde só marcamos uma flag). Página sem dono v4 (`EvalJS` recusa): manda o script sem perguntar, com intervalo dobrando de 16 s até ~8,5 min, porque página nunca carregada guarda cada cópia numa fila de 256 que é do mod dono. Precisa do host 0.14.0+ (EvalJS).
- **Script da página** (`webui/PageScript.h`): percorre o DOM e observa mudanças; troca só nós de texto e os atributos placeholder, title e o value de botões (aria-label e alt ficam: não aparecem e páginas buscam elementos por eles). Nunca mexe no que o jogador digita, script, style, code, pre, kbd, samp, contenteditable, translate="no", .notranslate, data-mat="no". A chave é o texto com espaços juntados (como a leitura de arquivo); os espaços das pontas voltam em volta da tradução. Se a página escrever o original de novo (React, Vue), traduz de novo; se a página desfizer a nossa escrita daquele texto naquele elemento mais de 6 vezes seguidas (menos de 1 s entre elas), ele fica 10 s sem tradução (um botão Ligado/Desligado ou várias linhas iguais não contam como briga). `<option>` sem value recebe value = texto original, para a página continuar recebendo o que espera. Pede de novo o que ainda não tem tradução com espera dobrando (4 s até 2 min). Testado num navegador com página falsa (texto, botão, dica, campo digitado, blocos de código, troca dinâmica, 3000 linhas): 6 mensagens em 12 s.
- **Leitura prévia** (`webui/Scan.cpp`), só arquivos soltos: JSON do PRiSMA Redux (`Data/SKSE/Plugins/PrismaMCMRedux/Configs`, chaves label, text, title, description, tooltip, help, info, header, pages, options, displayName, hint, category; fora "$CHAVE" e URLs) e HTML em `Data/PrismaUI/views`, `Data/Magelight` e `Data/SKSE/Plugins/Magelight/views` (páginas do próprio Magelight) (texto entre tags, cortado em toda tag como os nós que o script manda; placeholder e title; entidades comuns; espaços iguais ao \s do JS, incluindo o ideográfico; fora script, style, code, pre, textarea, template, title, noscript, kbd, samp, comentários). Um contexto por pasta de mod. Texto montado pelo script da página é aprendido na tela.
- **Desliga sozinho** (pedido do autor: "podemos fazer de um jeito mais simples? uma opção do próprio mat dentro do mcm talvez? ou um desativar automático em caso de erro?"; MCM descartado porque a MAT não tem .esp): o script conta os erros da página (`error`, `unhandledrejection`). Três erros até 2 s depois de uma escrita nossa, e nenhum fora disso: devolve os textos originais que ainda estão como escrevemos, para de observar e avisa o plugin, que registra no log e não põe o script de novo naquela página até o fim da sessão.
- **Chaves no `SKSE\Plugins\MCMAutoTranslator_WebUI.ini`** (saída manual, fora da descrição) ([General], 1 = ligado, padrão): PrismaUI, MagelightUI, ScanFiles. Saída para o jogador se as páginas de um framework não se derem bem com a tradução.
- **Fora, por limite técnico:** texto em servidor ou navegador fora do jogo (SkyrimNet, CHIM, Mantella), texto dentro de DLL ou .swf, kkEngine (CEF, sem manutenção), SKSE Menu Framework (vai no SMAT).
- Ponte: mensagens das páginas vão para uma thread nossa (nunca na thread de desenho dos frameworks), que pergunta ao principal e responde `window.__matApply([...])` pela API do framework dono da página. Fila de no máximo 64 mensagens; o excedente é descartado (a página pede de novo).

## 1.7.0 (23/12)

- Instalador FOMOD em cada pacote, na língua do pacote: duas caixas, pelo menos uma ("Textos do MCM", marcada; "Nomes dos mods na lista do MCM"). Cada caixa liga uma marca; a marca escolhe um de três INIs em `Options/` (prioridade: "Both" ganha). O zip continua em layout de Data, com o INI padrão na raiz, para quem descompacta à mão.
- `MCMAutoTranslator.ini`: `TranslateMCM` (padrão 1) e `TranslateModNames` (padrão 0). Só "1" ou "0"; outro valor fica no padrão, com aviso no log.
- `TranslateModNames=1`: `OnModNames` (Hook.cpp) traduz o campo `text` de cada item do `_modList` a partir de `modName` (o SkyUI escolhe o mod por `modIndex`) e reordena com `sortOn("text", CASEINSENSITIVE)`, como o próprio SkyUI faz.
- `TranslateMCM=0`: só `setModNames` é tocado, mais o título quando é um nome da lista; sem varredura prévia dos scripts. O arquivo opcional Web UI segue o próprio INI (`MCMAutoTranslator_WebUI.ini`).
