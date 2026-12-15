# mcmat_translator: results

Engine DLL of the MCM Auto Translator. Everything below was run on this machine on 2026-12-15
(AMD Ryzen 5 5600, Windows 11, MSVC 14.44 from VS 2022 Build Tools) with
`build\release\bin\mcmat_cli.exe`, which uses only the C API of `mcmat_translator.dll`.
Raw inputs and outputs are in `tests\`.

## Summary

- The Mozilla fork (`mozilla/translations`, `inference/`, commit `69c16b7`) builds with MSVC as a static
  library and loads the current Firefox models (`base`, `base-memory`). No MKL, no OpenBLAS, no vcpkg.
- `mcmat_translator.dll`: 6,258,176 bytes (5.97 MB), x64 Release, `/MT`, depends only on `KERNEL32.dll` and
  `SHELL32.dll`. Baseline x64 code; needs SSSE3 + SSE4.1 at run time (checked in `mcmat_load`, returns an error
  otherwise) and uses AVX2/AVX512 kernels by itself when the CPU has them.
- All compute happens on the calling thread. The DLL creates no thread, opens no log, writes nothing.
- One core, en-pt, 2000 short strings in one call: about 200 to 250 strings/s (860 to 1110 words/s) without the
  lexical shortlist, 215 to 390 strings/s with it. Model load: 0.10 to 0.25 s. Peak memory: 180 to 460 MB
  depending on the pair.
- **Recommendation: pass `shortlist_path = NULL`.** With the shortlist the result of a string depends on which
  other strings are in the same call, and small calls give broken words (section "Lexical shortlist").
- Portuguese comes out mostly Brazilian, with a minority of European forms (section "PT-PT or PT-BR").
- Placeholders `{0}`, `{1}%`, `%d` and newlines survived in every test. `<font>` tags survived in most, not all.
- Single words without context are the weak spot ("Disabled", "General", "Dragonborn", "Whiterun").

## a) en-pt, 60 mod-config-menu strings

Variant `base-memory` (Release), no shortlist, all 60 in one call. `\n` in the table is a real newline in the
text given to the engine (`mcmat_cli --unescape`).

| # | English | Portuguese (engine output) |
| ---: | --- | --- |
| 1 | Enable | Ativar |
| 2 | Enabled | Habilitado |
| 3 | Disabled | Desativado |
| 4 | General | General |
| 5 | Debug | Depuração |
| 6 | Settings | Configurações |
| 7 | Hotkeys | Teclas de acordo |
| 8 | Presets | Predefinições |
| 9 | Save | Salvar |
| 10 | Load | Carga |
| 11 | Reset to defaults | Redefinir para padrões |
| 12 | Uninstall | desinstalar |
| 13 | Enable follower looting | Habilitar saques de seguidores |
| 14 | Show notifications | Mostrar notificações |
| 15 | Loot radius | Raio de saque |
| 16 | Update interval | Intervalo de atualização |
| 17 | Maximum followers | Seguidores máximos |
| 18 | Carry weight bonus | Carregar bônus de peso |
| 19 | Combat style | Estilo de combate |
| 20 | Allow friendly fire | Permitir fogo amigável |
| 21 | Followers will pick up arrows after combat. Requires a save reload. | Os seguidores vão pegar flechas após o combate. Requer uma recarga de salvamento. |
| 22 | How often the mod checks for nearby enemies. Lower values are more responsive but may affect performance. | Quantas vezes o mod verifica se há inimigos próximos. Valores mais baixos são mais responsivos, mas podem afetar o desempenho. |
| 23 | Press this key to open the follower menu. | Pressione esta tecla para abrir o menu do seguidor. |
| 24 | Click to save the current settings to a file. | Clique para salvar as configurações atuais em um arquivo. |
| 25 | The settings file could not be loaded. | O arquivo de configurações não pôde ser carregado. |
| 26 | Loading settings... | Configurações de carregamento... |
| 27 | Default: {0} seconds | Padrão: {0} segundos |
| 28 | Cooldown: {0} seconds | Recarga: {0} segundos |
| 29 | Chance: {1}% | Chance: {1}% |
| 30 | Gold found: %d | O ouro encontrado: %d |
| 31 | Level %d of %d | Nível %d de %d |
| 32 | &lt;font color='#ff0000'&gt;Warning:&lt;/font&gt; this cannot be undone. | &lt;font color='#ff0000'&gt;Atenção:&lt;/font&gt; isso não pode ser desfeito. |
| 33 | &lt;font color='#00ff00'&gt;Installed&lt;/font&gt; | &lt;font color='#00ff00'&gt;Instalado&lt;/font&gt; |
| 34 | This option is not available.\nInstall the required mod first. | Esta opção não está disponível.\nInstale o mod necessário primeiro. |
| 35 | Stamina | Resistência |
| 36 | Magicka | Magicka |
| 37 | Health | Saúde |
| 38 | Dragonborn | DragonbornTradução |
| 39 | Whiterun | WhiterunTradução |
| 40 | Lydia | Lídia |
| 41 | Stamina cost per second while sprinting | Custo de resistência por segundo durante a corrida |
| 42 | Magicka regeneration multiplier | Multiplicador de regeneração Magicka |
| 43 | Lydia will carry your burdens. | A Lydia vai carregar os teus fardos. |
| 44 | Only works in Whiterun and other major cities. | Só funciona em Whiterun e outras grandes cidades. |
| 45 | The Dragonborn can absorb dragon souls. | O Dragonborn pode absorver almas de dragão. |
| 46 | Bleedout duration | Duração do bleedout |
| 47 | Essential followers cannot be killed. | Seguidores essenciais não podem ser mortos. |
| 48 | Toggle the HUD widget | Alterne o widget HUD |
| 49 | Widget X position | Widget X posição |
| 50 | Screen brightness | Brilho da tela |
| 51 | Username | Nome de usuário |
| 52 | Select a file | Selecionar um arquivo |
| 53 | Are you sure you want to delete this preset? | Tem certeza de que deseja excluir essa predefinição? |
| 54 | Mod version: 2.14.5 | Versão Mod: 2.14.5 |
| 55 | Shout cooldown multiplier | Multiplicador de cooldown de grito |
| 56 | Sneak attack damage | Sneak ataque dano |
| 57 | Lockpicking difficulty | Lockpicking dificuldade |
| 58 | Enable this if your game crashes on startup. | Ative isso se o seu jogo falhar na inicialização. |
| 59 | Requires SKSE and the Address Library. | Requer SKSE e a Biblioteca de Endereços. |
| 60 | Thank you for downloading this mod! | Obrigado por baixar este mod! |

### What the engine does to placeholders, tags and newlines

Plain-text mode (the engine's HTML mode is not used).

| Token | Result in the tests |
| --- | --- |
| `{0}`, `{1}%` | kept as they are, in the right place, in all 6 pairs |
| `%d` (one or two per string) | kept in all 6 pairs |
| newline | kept; each line is translated as its own paragraph, CRLF also kept |
| `<font color='#ff0000'>x</font>` | kept intact in en-pt, en-ru, en-ja, ru-en. **Broken in en-zh** (the opening `<` became `“` and quotes were added around the sentence). **Spaces added inside the tags in zh-en** (`<font ...> warning: </font>`). |
| leading and trailing spaces | kept |
| text with only numbers, symbols or a placeholder (`42`, `{0}`, `100%`, `---- *** ----`) | returned unchanged |
| empty or whitespace-only string | returns an empty string |
| emoji | kept |
| invalid UTF-8 | never sent to the engine (it would return an empty string); the DLL returns the input unchanged |

The engine gives no guarantee here: it is a neural model and the tokens are ordinary text to it. The plugin
should check, for every string, that each placeholder and tag of the source is still present in the output with
the same count, and keep the original text when it is not. For tags, translating the text between tags as
separate pieces and putting the tags back is safer than sending them through.

Other things seen:

- Single words with no context go wrong: `General` stays `General` (pt), `Disabled` becomes "disabled person"
  in ru/ja/zh (`Инвалиды`, `障害者`, `残疾人`), `Load` becomes `Carga`, `Apply` becomes `Candidate-se`,
  `Back` becomes `De volta`. A small fixed glossary for the common one-word menu labels, applied before the
  engine, would fix most of this.
- Unknown proper nouns alone can get an invented tail: `Dragonborn` gives `DragonbornTradução`, `Whiterun` gives
  `WhiterunTradução`. Inside a sentence they are kept (`Só funciona em Whiterun e outras grandes cidades.`).
  `Lydia` alone becomes `Lídia`.
- Capitalisation of a lone word is sometimes lost (`Uninstall` gives `desinstalar`).
- Sentence joins in CJK: sentences keep the separator of the *source*. English to Japanese/Chinese leaves an
  ASCII space after `。` (`…拾う。 セーブ…`); Chinese to English leaves no space after the full stop
  (`…the arrows.The archive…`). The plugin has to fix this after translation.
- Colons in en-ja / en-zh come out as ASCII `:` with irregular spacing (`チャンス:{1}%`).

### PT-PT or PT-BR

Of the 60 strings above, 59 are neutral or Brazilian and 1 has European forms:

- European: #43 `A Lydia vai carregar os teus fardos.` (article before the name, `teus`).
- Clearly Brazilian: `tela` (#50), `arquivo` (#24, #25, #52), `usuário` (#51), `Salvar` (#9, #24),
  `Configurações` (#6, #24, #25, #26), `excluir` (#53), `baixar` (#60), `Pressione` (#23), `Ative isso` (#58),
  `vão pegar` (#21).
- None of the forms listed in the task appeared: no `ecrã`, `ficheiro`, `utilizador`, `definições`,
  `a carregar`, `premir`.

A second list of 50 phrases chosen to provoke the difference (`tests\ptprobe_en.txt`):

| # | English | Portuguese (engine output) |
| ---: | --- | --- |
| 1 | Screen | Tela |
| 2 | Full screen | Tela cheia |
| 3 | File | Arquivo |
| 4 | Delete the file | Excluir o arquivo |
| 5 | User | Usuário |
| 6 | Settings | Configurações |
| 7 | Loading... | Carregando... |
| 8 | Loading, please wait... | Carregando, por favor, aguarde... |
| 9 | Press any key | Pressione qualquer tecla |
| 10 | Press E to activate | Pressione E para ativar |
| 11 | Mouse sensitivity | Sensibilidade do rato |
| 12 | Password | Senha |
| 13 | Save game | Salvar jogo |
| 14 | Your follower is waiting for you. | O seu seguidor está à sua espera. |
| 15 | You can change this later. | Você pode mudar isso mais tarde. |
| 16 | Do you want to continue? | Você quer continuar? |
| 17 | Download | Download |
| 18 | Team | Equipe |
| 19 | Register | Registar |
| 20 | Contact | Contato |
| 21 | Fact | Fato |
| 22 | Action | Ação |
| 23 | Section | Secção |
| 24 | Direction | Direção |
| 25 | Optimal | Ótimo |
| 26 | The follower is carrying your items. | O seguidor está carregando seus itens. |
| 27 | I am looking for my horse. | Estou à procura do meu cavalo. |
| 28 | He is running to the city. | Ele está correndo para a cidade. |
| 29 | Cell phone | Telefone celular |
| 30 | Train | Trem |
| 31 | Bus | Ônibus |
| 32 | Ice cream | Sorvete |
| 33 | Breakfast | Pequeno-almoço |
| 34 | Bathroom | Casa de banho |
| 35 | Fridge | Geladeira |
| 36 | Brown | Castanho |
| 37 | The mod is being updated. | O mod está sendo atualizado. |
| 38 | Controller | Controlador |
| 39 | Keyboard shortcuts | Atalhos de teclado |
| 40 | Default | Padrão |
| 41 | Cancel | Cancelar |
| 42 | Apply | Candidate-se |
| 43 | Back | De volta |
| 44 | Toggle | Alternar |
| 45 | Slider | Slider |
| 46 | Checkbox | Caixa de seleção |
| 47 | Tooltip | Dica de ferramenta |
| 48 | Dropdown menu | Menu suspenso |
| 49 | Show the health bar of your followers on the screen. | Mostre a barra de saúde de seus seguidores na tela. |
| 50 | If you are using a controller, hold the button to open the menu. | Se você estiver usando um controlador, segure o botão para abrir o menu. |

In this probe: 8 European results (`rato` #11, `O seu seguidor está à sua espera` #14, `Registar` #19,
`Secção` #23, `Estou à procura` #27, `Pequeno-almoço` #33, `Casa de banho` #34, `Castanho` #36) against a clear Brazilian majority (`Tela`, `Arquivo`, `Usuário`, `Carregando...`, `Senha`,
`Salvar jogo`, `Você`, `Equipe`, `Contato`, `Fato`, `Trem`, `Ônibus`, `Sorvete`, `Geladeira`, `está carregando`,
`está sendo atualizado`).

Conclusion: the output is **mixed but mostly Brazilian**, and the interface vocabulary (screen, file, user,
settings, save, loading, press) is Brazilian. The guess in DESIGN.md, that interface words would lean to
Portugal, did not hold in these 110 strings. The PT-PT to PT-BR swap list is still worth having, but it is short
and it is about other words: `rato`, `registar`, `secção`, `castanho`, `casa de banho`, `pequeno-almoço`,
`à procura`, `à sua espera`, `teu/tua/teus/tuas`, and the same family (`facto`, `equipa`, `contacto`, `ecrã`,
`ficheiro`, `utilizador` as a safety net, since they did not show up here but may with other inputs).

### Lexical shortlist

The registry ships a lexical shortlist (`lex.bin`) with each model. It limits the output vocabulary of each
*batch* to words that are likely translations of the words in that batch, which makes decoding faster. Side
effect measured here: **the translation of a string changes with the other strings in the same call**, and a
call with few strings can lack the word the model needs.

`Maximum followers`, en-pt:

| Call | Output |
| --- | --- |
| with shortlist, alone (or 20 copies of it) | `Máximam s` |
| with shortlist, among the 60 strings | `Seguidores máximos` |
| without shortlist, alone or among others | `Seguidores máximos` |

Same 60 strings translated one per call, with shortlist: `Save` gives `Salva`, `Carry weight bonus` gives
`Carredar bônus de peso`, `Shout cooldown multiplier` gives `Multiplicador de cooldown de gritamento`,
`Hotkeys` stays `Hotkeys`. Without the shortlist, one per call and 60 per call gave byte-identical output
(0 differences in 60).

With all 60 in one call, shortlist and no shortlist differ in 2 strings:

| # | English | No shortlist | With shortlist |
| ---: | --- | --- | --- |
| 32 | &lt;font color='#ff0000'&gt;Warning:&lt;/font&gt; this cannot be undone. | &lt;font color='#ff0000'&gt;Atenção:&lt;/font&gt; isso não pode ser desfeito. | &lt;font color='#ff0000'&gt;Aviso:&lt;/font&gt; isso não pode ser desfeito. |
| 46 | Bleedout duration | Duração do bleedout | Duração do Bleedout |

Cost of dropping it: roughly 1.1 to 1.6 times slower in the measurements below. Since the translation is done
once and cached, and stable output matters more (a cache keyed by source text must not depend on batch
composition), the tables in this file are without shortlist, and that is the recommended way to call
`mcmat_load`. `lex.bin` then does not need to be shipped (4 to 6 MB less per language).

## b) Speed and memory

2000 short strings (`tests\bench_en_2000.txt`: the list above, varied; 8808 words, 463 distinct strings),
one core. "Process CPU time" equals wall time in every run, which confirms a single core is used. The machine was
not idle (another build was running at times), so the same run varies by about 20%; the ranges are what was
seen over 2 to 6 runs.

| Run (en-pt, 2000 strings) | Time | Strings/s | Words/s |
| --- | ---: | ---: | ---: |
| no shortlist, one call | 7.8 to 10.2 s | 196 to 255 | 860 to 1120 |
| with shortlist, one call | 5.1 to 9.3 s | 215 to 394 | 950 to 1735 |
| no shortlist, 128 per call, strings sorted by length first | 10.9 s | 183 | 807 |
| no shortlist, 128 per call, original order | 14.0 s | 143 | 628 |
| no shortlist, 1 per call | 23.4 to 32.6 s | 61 to 85 | 270 to 376 |

Batching matters more than anything else: the engine groups sentences of similar length, so one string per
call is 3 to 4 times slower than a large call. A caller that wants to be able to stop between calls should sort
the queue by length and send 100 to 250 strings per call (about 0.5 to 1 s each).

All pairs, no shortlist, 2000 strings in one call (ru-en and zh-en: the 19 single-line test strings repeated):

| Pair | Variant | Load time | Time for 2000 | Strings/s | Working set after load | Peak working set |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| en-pt | base-memory | 0.10 to 0.15 s | 7.8 to 10.2 s | 196 to 255 | 94 MB | 218 MB |
| en-ru | base | 0.15 to 0.28 s | 10.6 to 14.2 s | 141 to 188 | 121 MB | 232 MB |
| en-ja | base-memory | 0.17 to 0.21 s | 7.7 to 8.8 s | 227 to 259 | 147 MB | 287 MB |
| en-zh | base-memory | 0.18 to 0.20 s | 7.9 to 11.8 s | 170 to 252 | 147 MB | 287 MB |
| ru-en | base-memory | 0.12 to 0.38 s | 7.4 to 12.4 s | 162 to 270 | 95 MB | 220 MB |
| zh-en | base | 0.25 to 0.39 s | 11.4 to 13.7 s | 146 to 175 | 204 MB | 462 MB |

- Load time includes reading the files, building the network and one warm-up translation inside `mcmat_load`,
  so the first `mcmat_translate` is not slower than the following ones. Files were in the OS cache; a cold disk
  adds the time to read 30 to 60 MB.
- Working set / peak are for the whole `mcmat_cli` process (about 10 MB without a model). The peak is reached
  while translating a 2000-string call; with 20 strings per call the en-pt peak was 179 MB. With ru-en and zh-en
  loaded together the process peaked at 465 MB.
- After `mcmat_unload` the process went back to 9 to 10 MB. 15 load/unload cycles and 900 translations showed
  no growth (`tests\robustness_output.txt`).
- Rough estimate for a big load order: 10 000 distinct MCM strings is 40 to 70 s of one core for en-pt.

### Baseline x64 build against /arch:AVX2 build

Same sources, same run, en-pt, 2000 strings, no shortlist:

| Build | Strings/s (3 runs) | Output |
| --- | --- | --- |
| `/arch:AVX2` (`release-avx2` preset) | 232, 244, 252 | reference |
| baseline x64 (`release` preset, the one that ships) | 236, 242, 236 | byte-identical |

No measurable difference: the time goes into intgemm's 8-bit kernels, which choose SSSE3 / AVX2 / AVX512 at
run time whatever the compiler flag is. So the shipped DLL is the baseline one, and it cannot hit an illegal
instruction on a CPU without AVX2.

## c) Other pairs, 20 strings each

No shortlist, 20 strings in one call.

### en-ru (`base`, Release Desktop)

| # | English | Russian |
| ---: | --- | --- |
| 1 | Enable | Включить |
| 2 | Disabled | Инвалиды |
| 3 | General | Генеральный |
| 4 | Debug | Отладка |
| 5 | Settings | Настройки |
| 6 | Enable follower looting | Включить мародерство подписчиков |
| 7 | Show notifications | Показать уведомления |
| 8 | Maximum followers | Максимум подписчиков |
| 9 | Followers will pick up arrows after combat. Requires a save reload. | Последователи будут подбирать стрелы после боя. Требуется перезагрузка сохранения. |
| 10 | Press this key to open the follower menu. | Нажмите на этот ключ, чтобы открыть меню подписчиков. |
| 11 | Default: {0} seconds | По умолчанию: {0} секунды |
| 12 | Chance: {1}% | Шанс: {1}% |
| 13 | Gold found: %d | Найдено золото: %d |
| 14 | &lt;font color='#ff0000'&gt;Warning:&lt;/font&gt; this cannot be undone. | &lt;font color='#ff0000'&gt;Предупреждение:&lt;/font&gt; это невозможно отменить. |
| 15 | This option is not available.\nInstall the required mod first. | Этот вариант недоступен.\nСначала установите необходимый мод. |
| 16 | Stamina | Выносливость |
| 17 | Magicka | Магия |
| 18 | Dragonborn | Драгонборн |
| 19 | Lydia will carry your burdens. | Лидия будет нести ваше бремя. |
| 20 | Only works in Whiterun and other major cities. | Работает только в Уайтране и других крупных городах. |

### en-ja (`base-memory`, Release)

| # | English | Japanese |
| ---: | --- | --- |
| 1 | Enable | 有効にする |
| 2 | Disabled | 障害者 |
| 3 | General | 将軍 |
| 4 | Debug | デバッグ |
| 5 | Settings | 設定 |
| 6 | Enable follower looting | フォロワーの略奪を可能にする |
| 7 | Show notifications | 通知を表示する |
| 8 | Maximum followers | 最大フォロワー数 |
| 9 | Followers will pick up arrows after combat. Requires a save reload. | 戦後、フォロワーは矢を拾う。 セーブリロードが必要です。 |
| 10 | Press this key to open the follower menu. | このキーを押して、フォロワーメニューを開きます。 |
| 11 | Default: {0} seconds | デフォルト: {0} 秒 |
| 12 | Chance: {1}% | チャンス:{1}% |
| 13 | Gold found: %d | 金が見つかりました:%d |
| 14 | &lt;font color='#ff0000'&gt;Warning:&lt;/font&gt; this cannot be undone. | &lt;font color='#ff0000'&gt;警告:&lt;/font&gt; これは元に戻すことはできません。 |
| 15 | This option is not available.\nInstall the required mod first. | このオプションは利用できません。\nまず必要なMODをインストールしてください。 |
| 16 | Stamina | スタミナ |
| 17 | Magicka | マジックカ |
| 18 | Dragonborn | ドラゴンボーン |
| 19 | Lydia will carry your burdens. | リディアはあなたの重荷を背負うことになる。 |
| 20 | Only works in Whiterun and other major cities. | ホワイトランや他の主要都市でのみ活動しています。 |

### en-zh (`base-memory`, Release)

| # | English | Chinese |
| ---: | --- | --- |
| 1 | Enable | 启用 |
| 2 | Disabled | 残疾人 |
| 3 | General | 通用 |
| 4 | Debug | 调试 |
| 5 | Settings | 设置 |
| 6 | Enable follower looting | 允许跟踪者抢劫 |
| 7 | Show notifications | 显示通知 |
| 8 | Maximum followers | 最大关注者 |
| 9 | Followers will pick up arrows after combat. Requires a save reload. | 队员们将在战斗后拿起箭矢。 需要重新加载保存。 |
| 10 | Press this key to open the follower menu. | 按下此键以打开关注者菜单。 |
| 11 | Default: {0} seconds | 默认值:{0} 秒 |
| 12 | Chance: {1}% | 机会:{1}% |
| 13 | Gold found: %d | 发现黄金:%d |
| 14 | &lt;font color='#ff0000'&gt;Warning:&lt;/font&gt; this cannot be undone. | “font color='#ff0000'&gt; 警告:&lt;/font&gt; 这个无法撤销。” |
| 15 | This option is not available.\nInstall the required mod first. | 此选项不可用。\n先安装所需的模组。 |
| 16 | Stamina | 耐力 |
| 17 | Magicka | 魔法 |
| 18 | Dragonborn | 龙莓 |
| 19 | Lydia will carry your burdens. | 莉迪亚会背负你的重担。 |
| 20 | Only works in Whiterun and other major cities. | 仅在怀特伦和其他主要城市工作。 |

**Simplified confirmed.** The output uses characters that exist only in Simplified Chinese: `启用` (Traditional
`啟用`), `设置` (`設置`), `调试` (`調試`), `显示` (`顯示`), `关注` (`關注`), `龙` (`龍`), `战斗` (`戰鬥`), `键`
(`鍵`), `选项` (`選項`). Checked by script: 26 Simplified-only characters found, none of their Traditional
counterparts present in the 20 outputs. (The registry has a separate `en-zh_hant` pair
for Traditional.)

### ru-en (`base-memory`, Release)

| # | Russian | English |
| ---: | --- | --- |
| 1 | Включить | Include |
| 2 | Отключено | Disabled |
| 3 | Общие | General |
| 4 | Отладка | Debugging |
| 5 | Настройки | Settings |
| 6 | Включить сбор добычи спутниками | Include the collection of production by satellites |
| 7 | Показывать уведомления | Show notifications |
| 8 | Максимум спутников | Maximum of satellites |
| 9 | Спутники будут подбирать стрелы после боя. Требуется перезагрузка сохранения. | Satellites will pick up arrows after battle. Reloading saves are required. |
| 10 | Нажмите эту клавишу, чтобы открыть меню спутника. | Press this key to open the satellite menu. |
| 11 | По умолчанию: {0} сек. | Default: {0} sec. |
| 12 | Шанс: {1}% | Chance: {1}% |
| 13 | Найдено золота: %d | Found gold: %d |
| 14 | &lt;font color='#ff0000'&gt;Внимание:&lt;/font&gt; это действие нельзя отменить. | &lt;font color='#ff0000'&gt;Attention:&lt;/font&gt; this action cannot be canceled. |
| 15 | Эта опция недоступна.\nСначала установите необходимый мод. | This option is not available.\nInstall the required mod first. |
| 16 | Запас сил | Reserve of forces |
| 17 | Магия | Magic |
| 18 | Довакин | Dovakin |
| 19 | Лидия понесёт вашу ношу. | Lydia will carry your burden. |
| 20 | Работает только в Вайтране и других крупных городах. | It works only in Vaitran and other major cities. |

### zh-en (`base`, Release Desktop)

| # | Chinese (Simplified) | English |
| ---: | --- | --- |
| 1 | 启用 | Enabled |
| 2 | 已禁用 | Banned |
| 3 | 常规 | General |
| 4 | 调试 | Commissioning |
| 5 | 设置 | Setup |
| 6 | 启用随从拾取战利品 | Enable followers to pick up loot |
| 7 | 显示通知 | Display notification |
| 8 | 最大随从数量 | Maximum number of followers |
| 9 | 战斗结束后随从会捡起箭矢。需要重新读取存档。 | After the battle, the attendants will pick up the arrows.The archive needs to be read again. |
| 10 | 按下此键打开随从菜单。 | Press this key to open the menu. |
| 11 | 默认值：{0} 秒 | Default: {0} seconds |
| 12 | 几率：{1}% | Chances: {1}% |
| 13 | 找到金币：%d | Find the gold coin: %d |
| 14 | &lt;font color='#ff0000'&gt;警告：&lt;/font&gt;此操作无法撤销。 | &lt;font color='#ff0000'&gt; warning: &lt;/font&gt;This operation cannot be revoked. |
| 15 | 此选项不可用。\n请先安装所需的模组。 | This option is not available.\nPlease install the required module first. |
| 16 | 耐力 | Endurance |
| 17 | 魔法 | Magic |
| 18 | 龙裔 | Dragons |
| 19 | 莉迪亚会替你背负重担。 | Lydia will carry the burden on you. |
| 20 | 仅在雪漫城和其他主要城市有效。 | It is only valid in the snowy city and other major cities. |

Quality notes for these pairs: full sentences are understandable in all five; game terms are not known
(`спутники` as followers becomes `satellites`, `Довакин` becomes `Dovakin`, `龙裔` becomes `Dragons`, `雪漫城`
becomes `the snowy city`, `followers` becomes social-media followers in ru/ja/zh: `подписчиков`, `フォロワー`,
`关注者`). A per-language glossary of Skyrim terms would be needed for good results; that is outside the engine.

## d) Build, size, dependencies

### Models

| Pair | Variant | Registry status | model.bin (MB) | vocab (MB) | lex.bin (MB) | Needed without shortlist (MB) |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| en-pt | base-memory | Release | 30.1 | 0.78 (shared) | 3.8 | 30.9 |
| en-ru | base | Release Desktop | 41.0 | 0.86 (shared) | 2.6 | 41.9 |
| en-ja | base-memory | Release | 41.8 | 1.55 (2 files) | 3.9 | 43.4 |
| en-zh | base-memory | Release | 41.8 | 1.51 (2 files) | 4.3 | 43.3 |
| ru-en | base-memory | Release | 30.1 | 0.91 (shared) | 4.2 | 31.0 |
| zh-en | base | Release Desktop | 56.7 | 1.30 (shared) | 8.8 | 58.0 |

Exact URLs, original names, sizes and SHA-256: `..\models\SOURCES.md` (written by `tools\fetch_models.py`).
The six `model.bin` files match the SHA-256 published in the registry. Layout:
`models\<src>-<trg>\model.bin`, `vocab.src.spm`, `vocab.trg.spm`, `lex.bin`. For pairs with one shared
vocabulary the same file is stored under both vocab names; the DLL notices identical content and loads it once.

### Binaries

| File | Bytes |
| --- | ---: |
| `build\release\bin\mcmat_translator.dll` | 6,258,176 |
| `build\release\bin\mcmat_cli.exe` | 185,856 |

`dumpbin /dependents mcmat_translator.dll`:

```
  Image has the following dependencies:

    KERNEL32.dll
    SHELL32.dll
```

Exports: `mcmat_free`, `mcmat_load`, `mcmat_translate`, `mcmat_unload`, `mcmat_version` (undecorated).
Static CRT (`/MT`): no VC++ redistributable needed. `SHELL32.dll` is there for a single import, `SHGetFolderPathW`, used by path helper code bundled in Marian
that this DLL never calls.

### Build steps

```
powershell -ExecutionPolicy Bypass -File build.ps1
```

`build.ps1` does everything from an empty `extern\` folder:

1. `git clone --filter=blob:none --no-checkout https://github.com/mozilla/translations` into
   `extern\translations`, sparse checkout of `inference/`, checkout of commit
   `69c16b73f5e907466799d79e14b8df2241479c41`.
2. `git submodule update --init --depth 1` for exactly three submodules: `inference/3rd_party/ssplit-cpp`
   (`a311f98`), `inference/marian-fork/src/3rd_party/sentencepiece` (browsermt fork, `ae41b77`),
   `inference/marian-fork/src/3rd_party/intgemm` (`f740151`).
3. `git apply` of the two patches in `patches\`.
4. `env.cmd cmake --preset release` and `env.cmd cmake --build --preset release`. `env.cmd` calls
   `vcvars64.bat` and puts the CMake (3.31) and Ninja that come with Visual Studio first in `PATH`, so the
   MinGW ones are never used. PCRE2 10.44 (for the sentence splitter) is downloaded by CMake `FetchContent`
   from the official release tarball, SHA-256 pinned, and built static without JIT.
5. `dumpbin /dependents` on the result.

A full build takes about 5 minutes on this machine. Tested from a clean copy (only `CMakeLists.txt`,
`CMakePresets.json`, `build.ps1`, `env.cmd`, `patches\`, `src\`): see "Clean-checkout test" at the end.

Upstream's own `inference/CMakeLists.txt` is not used. `CMakeLists.txt` here adds `marian-fork` as a
subdirectory with `USE_MKL=OFF`, `COMPILE_CUDA=OFF`, `COMPILE_LIBRARY_ONLY=ON`, `USE_STATIC_LIBS=ON`, BLAS
lookup disabled, and builds `ssplit` (2 files) and `bergamot-translator-source` (the same 15 files as upstream)
directly, with Marian's compiler flags and definitions.

### Patches (complete list of changes to third-party code)

`patches\0001-marian-fork.patch` (applies in `extern\translations`):

| File | Change | Why |
| --- | --- | --- |
| `inference/marian-fork/src/tensors/cpu/prod_blas.h`, `prod.cpp` | new backend `USE_MCMAT_SGEMM` next to the existing BLAS / ONNX / Ruy ones; calls `mcmat_sgemm` | no MKL or OpenBLAS. The models are 8-bit: the only float matrix product left is the attention dot product, done by `src\mcmat_sgemm.cpp` (110 lines, single thread) |
| `inference/marian-fork/src/common/logging.cpp` | `getCallStack()` returns a fixed string when `MARIAN_NO_CALLSTACK` is defined | otherwise every `ABORT` runs `SymInitialize` on the whole host process and pulls in `dbghelp.dll` |
| `inference/marian-fork/CMakeLists.txt` | `git submodule update --init --recursive` skipped when `MARIAN_SKIP_SUBMODULE_UPDATE` is set | it fetched every submodule of the parent repository (emsdk, kenlm, fbgemm, onnxjs: about 500 MB) |

`patches\0002-sentencepiece.patch` (applies in `inference/marian-fork/src/3rd_party/sentencepiece`):

| File | Change | Why |
| --- | --- | --- |
| `src/error.cc`, `src/common.h` | with `SPM_THROW_ON_ABORT`, `error::Abort()` / `error::Exit()` throw `std::runtime_error` instead of calling `exit()`, and `~Die()` is `noexcept(false)` | a failed `CHECK` inside SentencePiece would otherwise end the game process |

No source file of bergamot-translator itself is changed.

### Abort / exit paths

What was done:

- `marian::setThrowExceptionOnAbort(true)`: every `ABORT` / `ABORT_IF` in Marian and bergamot throws
  `MarianRuntimeException`; all five API functions catch everything. Seen working: wrong files, truncated
  files and damaged shortlists return `NULL` with a message (`tests\robustness_output.txt`, 62 checks, all
  pass, including random bytes as model / vocab / shortlist).
- Marian's loggers are registered with a null sink, level off; SentencePiece log level raised so only fatal
  messages would print. Marian's `createLoggers()` is never called, so its `std::set_terminate` handler and
  signal handlers are never installed.
- Inputs are checked before the engine sees them: file size and Marian header of the model
  (`validateBinaryModel`), size fields and offset table of the shortlist, UTF-8 validity of every text, CPU
  features.
- Files are read with `CreateFileW` (UTF-8 path converted to UTF-16, `\\?\` prefix added above 240
  characters) into memory. Tested with a path containing Cyrillic, Portuguese accents and Japanese, and with a
  370-character path.

What is left, honestly:

1. **Model contents are trusted beyond the header.** `validateBinaryModel` only checks that the file is long
   enough for what its header announces. A model file with a valid header and wrong tensor data or shapes can
   make Marian read out of bounds: that is an access violation, not a C++ exception, and it is not caught. The
   vocabulary must also belong to the model: a mismatched pair with the same sizes loads and returns garbage
   text (tested, no crash), but a vocabulary larger than the model's embedding table is not ruled out as a
   crash. Mitigation for the plugin: verify the SHA-256 of `model.bin` (values in `SOURCES.md`) before the first
   load, or at least the exact file sizes.
2. **Shortlist entries are not checked against the vocabulary size** (only the header and offsets are). A
   shortlist from another pair with a bigger vocabulary could index out of range. Not using the shortlist, as
   recommended, removes this.
3. `exit()` calls that still exist in the linked code but cannot be reached through this API: Marian's command
   line parser (`--help`, `--version`, `--dump-config`, in `config_parser.cpp` / `cli_wrapper.cpp`), bergamot's
   `parser.h` command line class. The DLL never parses a command line.
4. `std::abort()` in `intgemm/aligned.h` and bergamot's `aligned.h` exists only in the "no exceptions" branch of
   an `#if`; the build has exceptions on, so the allocation failure throws `std::bad_alloc`, which is caught.
5. Things no wrapper can rule out: an exception thrown while another is being unwound or from a `noexcept`
   destructor inside the libraries (`std::terminate`), stack overflow, out-of-memory inside a `noexcept`
   function, CRT invalid-parameter failures. None was seen in the tests. Out of memory in normal paths is a
   caught `std::bad_alloc`.
6. With invalid arguments the API cannot check (a dangling `mcmat_model*`, an `outputs` array shorter than
   `count`, a string that is not NUL-terminated) the behaviour is undefined, as for any C API.

### Notes for the SKSE plugin

- **Thread safety:** every function may be called from any thread. One internal lock serialises `mcmat_load`,
  `mcmat_translate` and `mcmat_unload` across all models, so two calls never compute at the same time (this is
  also what guarantees "one core"). A second caller simply waits. `mcmat_free` and `mcmat_version` take no lock.
- **Compute thread:** all compute runs on the thread that calls. The DLL creates no thread (process thread
  count unchanged in the test), changes no priority or affinity. Lowering the priority of the calling thread
  is enough.
- **A call cannot be interrupted.** To be able to pause when the player leaves the menu, send bounded chunks
  (100 to 250 strings sorted by length is about 0.5 to 1 s).
- **Memory:** `outputs[i]` is allocated with the DLL's own `malloc` (static CRT): free it only with
  `mcmat_free`. On failure `outputs` is not written at all. The model costs about 95 to 205 MB while loaded and
  up to about 220 to 460 MB at peak in a 2000-string call; unload it when the queue is empty (the test showed
  the memory returning to the OS).
- **Warm-up:** done inside `mcmat_load` (0.1 to 0.4 s in total with warm file cache). No slow first call.
- **After a failed `mcmat_translate` with return code 5** (an exception inside the engine) the model is marked
  failed and every later call on it returns 2: unload and load again. Return codes: 0 ok, 1 bad arguments,
  2 model in failed state, 3 internal count mismatch, 4 out of memory copying results, 5 engine exception.
- **Empty output:** an empty or whitespace-only input gives an empty output; a text made only of characters the
  vocabulary cannot represent can do the same. Treat "empty output for non-empty input" as "not translated".
- **Do not unload the DLL while a call is running**, and prefer not to `FreeLibrary` it at all before process
  exit (it holds static state of Marian and spdlog; unloading was not tested).
- Sentence splitting uses ssplit-cpp's regular expressions with no language-specific prefix list (Firefox's
  WASM build uses ICU through JavaScript instead). For short menu texts this made no visible difference;
  abbreviations with a period in the middle of a help text ("e.g. this") may be split into two sentences.

### Licences

- bergamot-translator sources and the models: MPL-2.0 (Mozilla). `src\mcmat_*.{h,cpp}` here are MPL-2.0 too.
- Marian (marian-fork): MIT. intgemm: MIT. SentencePiece: Apache-2.0. ssplit-cpp: Apache-2.0. PCRE2: BSD-3-Clause.
  yaml-cpp, spdlog, CLI11, pathie-cpp, zlib and the other pieces bundled inside Marian keep their own
  permissive licences (see `extern\translations\inference\marian-fork\src\3rd_party`).
- The published mod has to include the licence texts, a pointer to the source (this folder, the two patches and
  the pinned commit are enough to rebuild), and `models\SOURCES.md` next to the models.

### Clean-checkout test

Done on 2026-12-15: a copy holding only `CMakeLists.txt`, `CMakePresets.json`, `build.ps1`, `env.cmd`,
`patches\` and `src\` was built with `build.ps1` in an empty temporary folder. It cloned the sources (72 MB in
`extern\`), applied both patches, built `mcmat_translator.dll` (6,260,224 bytes; the 2 KB difference to the DLL
above comes from the different source path embedded in messages) and its `mcmat_cli.exe` produced output
identical to `tests\out_en-pt.txt` for the 60 strings. The first attempt failed in `build.ps1` at the
"already applied?" check (PowerShell treated git's expected error text as fatal); that check now runs through
`cmd` and the second run passed. The run from a completely empty folder therefore covered clone + submodules in
the first attempt and patch + configure + build in the second, not all in one go.

### Files

| Path | What |
| --- | --- |
| `src\mcmat_translator.h` | the C API |
| `src\mcmat_translator.cpp` | the DLL |
| `src\mcmat_sgemm.cpp` | float matrix product used by Marian's attention |
| `src\mcmat_cli.cpp` | test CLI: `mcmat_cli [--unescape] [--no-shortlist] [--batch N] <modeldir> < in.txt > out.txt` |
| `CMakeLists.txt`, `CMakePresets.json`, `env.cmd`, `build.ps1` | build |
| `patches\` | the two patches to third-party code |
| `tools\fetch_models.py` | downloads the models and writes `models\SOURCES.md` |
| `tests\mcm_en.txt`, `ptprobe_en.txt`, `mcm20_*.txt`, `bench_*.txt` | inputs |
| `tests\out_*.txt`, `out20_*.txt` | outputs shown in this file |
| `tests\robustness.py`, `robustness_output.txt` | API robustness test (ctypes) and its last output |
