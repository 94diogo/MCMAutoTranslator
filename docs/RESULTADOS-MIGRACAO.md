# Resultados da migração para o Auto Translation Core

Branch: `migracao-core` (MCM e Core). Nada publicado no Nexus.

## 1. Problema encontrado antes da migração (status: bloqueado para publicação)

- O commit `5ab4cd9` (1.9.0, 26/12/2026) fez a DLL principal carregar o motor só de `Data\SKSE\Plugins\TranslationCore` (`native/src/Engine.cpp`, `LoadDll`). Sem essa pasta, `Translate` devolve `kUnavailable`.
- Os pacotes antigos de 1.9.3 (10 línguas + polonês) continuam com `mcmat_translator.dll` e `models/` em `SKSE\Plugins\MCMAutoTranslator`, e não trazem a pasta `TranslationCore`.
- Evidência: a DLL principal dentro de `releases/1.9.3/upload/MCM Auto Translator 1.9.3 - Polish.zip` (SHA-256 começa `0abcc756`) é a mesma de `native/build/release/MCMAutoTranslator.dll`, e contém a string `TranslationCore.dll` em UTF-16. O motor dentro do zip (`18bfdd47`) é igual a `translator/bin/mcmat_translator.dll`.
- Status: **provável regressão, não testada no jogo.** O teste no jogo fica pendente (ver seção 6).
- Efeito: os 11 pacotes antigos de 1.9.3 não traduzem. Os 8 pacotes leves das línguas novas dependem do Core e não são afetados por esse ponto.
- Correção prevista: etapa F (um pacote de núcleo por idioma para as 11 línguas antigas), que faz a DLL principal achar o motor. Publicar a correção depende do autor.

## 1b. Etapa 0 (status atual)

- 0.1 feito: zip 1.9.3 de polonês sem `TranslationCore` em nenhum caminho (`releases/1.9.3/upload`).
- 0.2 feito: decisão D1 em `docs/DECISOES-MIGRACAO.md`; ponte implementada em `native/src/Engine.cpp` (commit `2f64d8b`). Build: `tools/build.cmd`, 18/18 passos, 0 erros. A DLL nova contém as duas cadeias (`TranslationCore.dll` e `mcmat_translator.dll`).
- 0.3 feito (offline): T10 e T11 rodados com o motor real pelo harness (`docs/testes-migracao/T10-T11-ponte.txt`, 5 casos). A escolha do motor agora é por par (commit `7e951dc`). Pendente: aviso curto na tela, que hoje é só log; confere-se no jogo.

## 2. Etapa 2, item 1 (troca da DLL própria pelo núcleo)

Status: **parcial, já existe no código.** `Engine.cpp` já usa `TC_GetApi(1)` do núcleo. Falta:
- empacotar sem `mcmat_translator.dll` e sem `models/` (item B: arquivo único);
- conferir o golden set em pt-BR com a DLL do núcleo (critério 2).

## 3. Demais itens

| Item | Status |
|---|---|
| Golden set pt-BR com o núcleo (critério 2) | pendente |
| Arquivo único do MAT (item B) | pendente |
| Web UI: diff da tabela Api1 (W1) | pendente |
| Pacotes de núcleo das 11 línguas antigas (item F, no Core) | pendente |
| Testes T1 a T19 e W2 a W4 | pendente |

## 4. Decisões

- Nenhuma decisão tomada ainda além das já registradas no PLANO.md.

## 5. Para aprovação do autor (antes de publicar)

- Publicação de qualquer arquivo no Nexus, inclusive correção dos pacotes 1.9.3.
- Retirar ou não a 1.9.3 enquanto as 11 línguas estiverem quebradas.
- Confirmação de licença MPL 2.0 do núcleo.
- Revisão de qualidade de urdu, marathi e chinês tradicional.
- Remoção dos 19 arquivos atuais do MAT no Nexus.
- Web UI novo ou não.
- Conferência das imagens de glifos (docs/testes-migracao/glifos/).

## 6. Testes de jogo pendentes (perfil MmXJHs_Hg)

Preencher quando houver a versão nova. Cada item: o que instalar, o que abrir, o que conferir, o que esperar no log (`Documents\My Games\Skyrim Special Edition\SKSE\` e `Papyrus.0.log`).

1. Confirmar o problema da seção 1 com o zip 1.9.3 de polonês: abrir o menu MCM e ver se as traduções aparecem. Esperado no log: `engine: cannot load ...TranslationCore.dll`.
2. Depois da correção: o mesmo teste com cada uma das 11 línguas antigas.
3. Árabe, urdu, marathi e chinês tradicional com o arquivo único e o núcleo de cada um (exibição das letras, ligação das letras no árabe e no urdu).
4. Núcleo ausente: tirar a pasta `TranslationCore`; o jogo não pode travar; aparece aviso curto (até 50 caracteres).
5. Troca de idioma no meio da sessão (T16).
6. Web UI com Prisma UI e Magelight UI (W2 e W3 no jogo).


## 7. Etapa 1 (golden pt-BR, 27/12)

- 1.1 feito parcialmente: ponte 42/42 iguais ao golden anterior. Núcleo 39/42. Detalhe em `docs/testes-migracao/golden-pt-BR/RESULTADO.txt`.
- 1.2: a causa do desvio está no núcleo (proteção de tokens, `f7f6af8`), não no Pipeline, Text ou Store. Não corrigido por opção conservadora; decisão D2 pendente de aprovação.
- Bloqueio: critério 1 do goal (golden com núcleo igual) fica aberto até o autor decidir D2.

## 8. Etapa 2 (arquivo único, 27/12)

- 2.1 feito: `tools/package_unico.py` monta `dist/MCM Auto Translator 2.0.0.zip` (1,10 MB, 84 entradas, sem motor, modelos ou fonte). DLL 2.0.0 (versão em `native/CMakeLists.txt` e `native/src/main.cpp`).
- 2.2 feito: escolha do idioma no FOMOD (D4), texto em inglês (D5), fontconfig só para polonês (D6), núcleo obrigatório (D3).
- 2.3 feito offline: T12, T13 (57 cenários de instalador), T14, T18 em `docs/testes-migracao/T12-T18-unico.txt`; T15, T16 e T17 pelo motor (mesma pasta).
- Limitações: T16 troca entre dois núcleos ainda não foi testada (só existe en-ar no núcleo de teste). O instalador foi simulado por `tools/teste_unico.py`, não rodado no Vortex/MO2. Os testes T1 a T9 e T19 ficam para a Etapa 5.
- 2.4: descrição e changelog em `releases/2.0.0/upload/` (descrição revisada pelo linkedin-humanizer, modo strict; poucas trocas). Nada publicado.
- Pendências para o autor: publicação do Core de 11 idiomas (Etapa 3) antes de qualquer arquivo novo do MAT; a descrição diz que todo idioma precisa do Core.

## 9. Etapa 3 (pacotes do núcleo, 27/12)

- Correção: a DLL dos pacotes é a mesma de 0.1.1 (sha256 74d74ee1, confirmado pelo Core). A versão 0.2.0 depende de decisão do autor.
- Os 19 pacotes foram gerados como 0.2.0 em `releases\<código>\TranslationCore-<código>-0.2.0.zip` (fora do Git, nada publicado no Nexus).
- Pares: os 10 `en-X` que faltavam (pt, ru, ja, zh, es, ko, it, de, fr, pl) vieram do MCM, conferidos por tamanho e SHA-256 contra o registro do MCM. Os 8 idiomas novos já tinham os pares.
- `tools/teste_pacote_nucleo.py`: 19 de 19 OK. Confere FOMOD, caminhos, ausência de lex.bin, pares, hashes contra manifest, DLL do zip igual à de `native/build`, e tradução ar-en com a DLL extraída do próprio zip.
- `tools/simula_fomod.py`: 19 de 19 OK, todos os cenários de origem.
- Golden de en-pt do núcleo: 40 de 43 linhas iguais à referência. As 3 diferentes são as da decisão D2 (proteção de tokens), sem mudança nova.
- Lote (item H): decisão D10, 10 linhas por chamada.
- Correções feitas nas ferramentas durante a etapa, no repositório do núcleo (commit d72f8f4 no branch migracao-core, enviado ao GitHub):
  - `teste_pacote_nucleo.py` e `simula_fomod.py` exigiam en-en e pl-en. Agora a regra é por destino.
  - `simula_fomod.py` lia o plugin da fonte opcional como se fosse uma origem.
- Limitações: os testes de pacote e de simulação não rodam o instalador de verdade (Vortex/MO2). Os textos do instalador nos 9 idiomas antigos não foram revisados (D9).

## 10. Etapa 4 (Web UI) e estado geral (27/12)

Status por item do goal (feito, bloqueado ou pendente):

| Item | Status | Evidência |
|---|---|---|
| W1 diff da tabela Api1 contra o 1.9.3 | feito: igual (sem mudança na struct, nas assinaturas, nem em MCMAT_GetApi); `Route` não é exportada | `tools/teste_webui_api1.py`, `docs/testes-migracao/webui/W1-diff-api1.txt` |
| C2 (Web UI não muda, fica 1.6.0) | feito | mesma saída do W1 |
| C3 (adaptar Web UI) | não aplicável | — |
| W2 carga com o principal novo (tabela v1, IsReady falso antes do jogo, versão 2 recusada) | feito fora do jogo | `tools/teste_webui_principal.py`, `docs/testes-migracao/webui/W2-W4-principal.txt` |
| W3 Lookup com as 42 linhas do golden | feito, com DIVERGÊNCIA: 40 de 42 traduzidas; 13 linhas diferentes do golden pt-BR | `docs/testes-migracao/webui/W3-resumo.txt` |
| W4 sem o principal, o Init registra o erro | feito (verifica a exportação ausente; o Init não roda dentro do SKSE) | mesma saída do W2-W4 |
| C4 DESIGN.md e README.md com a versão mínima do principal (1.6.0) | feito | commit da Etapa 4 |
| D descrição e changelog do Web UI | não mudou (Web UI 1.6.0); descrição do MAT já está em `releases/2.0.0/upload` | — |
| E revisão do diff contra o plano | pendente (revisão Opus não rodou) | — |
| Golden pt-BR com pipeline completo (criterio 2) | DIVERGE: 13 de 42 linhas. Não verificado se o golden de 27/12 usou corrections.txt; linhas 'Chance: {1}%' e 'Dragonborn' ficam sem tradução no Store | `docs/testes-migracao/webui/W3-resumo.txt` |
| T18 pacotes do núcleo (11 antigos) | feito: `teste_pacote_nucleo.py` OK nos 11; `simula_fomod.py` rodou | log da sessão (scratchpad) |
| T18 MAT: sem DLL de motor, modelo, fonts_en.swf, lex.bin | feito: zip do MAT 2.0.0 com 84 entradas, nenhuma proibida | verificação feita em 27/12 |
| T1 a T17, T19 | pendentes (não rodados nesta sessão) | — |

### Testes de jogo pendentes (perfil MmXJHs_Hg)

Não foi testado no jogo nada desta etapa. Passo a passo quando o autor for testar:
1. Instalar o núcleo do idioma escolhido e o MCM 2.0.0 no perfil MmXJHs_Hg.
2. Abrir o jogo e conferir no log do SKSE: linha "engine: core loaded" para o par do idioma.
3. Conferir no menu de MCM que as telas estão traduzidas.
4. Web UI: instalar o principal 2.0.0 e o Web UI 1.6.0; abrir Prisma UI e Magelight UI e conferir o log.
5. Idioma ausente: remover a pasta do núcleo e conferir que o jogo não trava e o log tem o aviso curto.
6. Troca de idioma no meio da sessão (T16) e idiomas com glifos novos (árabe, urdu, marathi, vietnamita).

### Para aprovação do autor antes de publicar

Publicação (nada foi publicado nesta etapa); confirmação da licença MPL 2.0; revisão de qualidade de urdu, marathi e chinês tradicional; remoção dos 19 arquivos atuais do MAT no Nexus; Web UI novo ou não (decisão atual: não); conferência das imagens de glifos; versão 0.2.0 do núcleo ou 0.1.x; origens bn, hi, id e tr no FOMOD (D8).

## 11. Teste no jogo: MAT 2.0.0 + núcleo PTBR (27/12, perfil MmXJHs_Hg)

Feito: MCM Auto Translator 2.0.0 (zip de `dist/`, idioma português, só textos do MCM) e `Auto Translation Core - Portuguese` 0.1.4 instalados no perfil de teste. Os MAT antigos de polonês (1.8.1 e PAT 1.2.0) foram desativados e os arquivos apagados pelo Vortex (84 arquivos; a remoção global não foi feita, porque valeria também para o perfil Default). Save de teste: "Continue" do perfil de teste.

Resultado no log (`Documents\My Games\Skyrim Special Edition\SKSE\MCMAutoTranslator.log`, 20:10):
- `MCM Auto Translator 2.0.0 game 1-6-1170-0`
- `engine: core loaded (translation-core 0.1.0 / motor mcmat 1.0.1)`
- `engine: model en-pt ready` (jogo em inglês, par en-pt)
- `scan: 541 keys, 78 to translate`
- `translated 78 texts from 3 mods`, sem erro
- Na tela de carregamento do menu: "MCM Auto Translator - Tradução dos MCMs concluída: 3 mods".

Não feito: conferir visualmente uma tela de MCM traduzida. A navegação do menu do Skyrim não respondeu ao mouse nem ao teclado nesta sessão.

Ponto em aberto: o log diz `translation-core 0.1.0`, mas o pacote instalado é o 0.1.4. Não sei se é texto antigo na DLL ou a versão real. Confirmar com a sessão do Core.

Ponto em aberto: o MAT 2.0.0 aparece no Vortex com um aviso amarelo, sem o botão Remove. A DLL está no staging e o jogo carregou o mod, então o aviso não impediu o teste.

## 12. Teste no jogo: os 19 idiomas, um por vez (27/12, perfil MmXJHs_Hg)

Método: para cada idioma, removi o núcleo anterior e instalei o MAT 2.0.0 (zip de `dist/`) escolhendo o idioma no instalador, depois o núcleo do idioma (0.1.4 onde existe, senão 0.2.0). Deploy, Play, Continue e Enter no "Yes" do save. Li o log e fechei o jogo pelo CloseMainWindow. Cópias de teste no Vortex: nenhuma sobrou (o zip do repositório fica no lugar).

| Idioma | Núcleo | Log (linhas principais) | Textos | Resultado |
|---|---|---|---|---|
| Português (BR) | 0.1.4 | en-pt ready, `translated 78 texts from 3 mods` (ver §11) | 78 | ok |
| Русский | 0.1.4 | en-ru ready | 290 de 4 mods | ok |
| 日本語 | 0.1.4 | en-ja ready | 290 de 4 mods | ok |
| 简体中文 | 0.1.4 | en-zh ready | 290 de 4 mods | ok |
| Español | 0.1.4 | en-es ready | 288 de 3 mods | ok |
| 한국어 | 0.1.4 | en-ko ready | 281 de 4 mods | ok |
| Italiano | 0.1.4 | en-it ready | 286 de 3 mods | ok |
| Deutsch | 0.1.4 | en-de ready | 288 de 3 mods | ok |
| Français | 0.1.4 | en-fr ready | 286 de 3 mods | ok |
| English | 0.1.4 | sem modelo en-en (o destino é o próprio inglês); só pt-en | 179 de 2 mods | ok |
| Polski | 0.1.4 | en-pl ready | 288 de 3 mods | ok |
| العربية | 0.2.0 | en-ar ready | 296 de 4 mods | ok |
| اردو | 0.2.0 | en-ur ready | 297 de 4 mods | ok |
| मराठी | 0.2.0 | en-mr ready | 299 de 4 mods | ok |
| 繁體中文 | 0.2.0 | en-zh_hant ready | 299 de 4 mods | ok |
| हिन्दी | 0.2.0 | en-hi ready | 290 de 4 mods | ok |
| বাংলা | 0.2.0 | en-bn ready | 290 de 4 mods | ok |
| Tiếng Việt | 0.2.0 | en-vi ready | 286 de 3 mods | ok |
| Íslenska | 0.2.0 | en-is ready | 287 de 3 mods | ok |

Em todos: `core loaded`, sem erro nem falha no log. A linha `translation-core 0.1.0` aparece igual nos pacotes 0.1.4 e 0.2.0 (mesmo ponto em aberto do §11).

Não feito neste ciclo: conferir visualmente uma tela de MCM traduzida em cada idioma. Só o log foi verificado.

Observações do instalador: a opção "Pre-populate installer options from existing mod" fazia o instalador abrir com português marcado; em cada rodada escolhi o idioma e conferi com zoom antes de avançar. Os núcleos 0.2.0 de árabe, urdu, marati, chinês tradicional, hindi, bengali e vietnamita pedem a fonte `fonts_en.swf` (marcada por padrão); o islandês não pede.


## 13. Publicação no Nexus (27/12)

Enviado: `MCM Auto Translator 2.0.0` como arquivo principal (id 7318625141308), zip de `dist/` com 1.157.085 bytes, sha256 5A5F155135C492346D56533F75CBEC6BACA47A7FA391D449B53F0C7DCE316C3F. Descrição e resumo de `releases/2.0.0/upload` trocados na mesma rodada (mod 203404, versão 2.0.0).

Os 19 arquivos de idioma continuam ativos na página até serem arquivados. O "Web UI add-on" (id 8656188) não está entre os 19 e ficou sem mudança.

Arquivados os 19 idiomas pela aba Files (menu da linha, "Archive", 28/12, pelo Chrome). Conferido pela API: 19 arquivados, 2 ativos (2.0.0 e Web UI add-on, este último sem mudança).

Dependências do arquivo 2.0.0 (28/12, pelo Chrome): requisitos legacy do mod: Address Library for SKSE Plugins, Auto Translation Core (nota: arquivo do idioma), SkyUI; SKSE64 em External resources. Descrição do arquivo com as dependências e opção 'Display requirements popup on download' marcada. Requisito por arquivo foi descartado: o Nexus teria fixado o Core em polonês 0.1.4, o que barraria os outros idiomas.
