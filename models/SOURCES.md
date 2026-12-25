# Model sources

Translation models from Mozilla's Firefox Translations project (https://github.com/mozilla/translations, https://github.com/mozilla/firefox-translations-models).

Licence: **Mozilla Public License 2.0** (MPL-2.0, https://www.mozilla.org/MPL/2.0/). The files are redistributed unmodified (only gunzipped and renamed); keep this file with them.

Registry: https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/db/models.json (generated 2026-12-24T00:44:16Z).
Variant rule: the one Firefox ships on desktop (`Release Desktop`, else `Release`; between two `Release` variants, base-memory).
Downloaded with `translator/tools/fetch_models.py`.

## en-pt

Variant: `base-memory`, release status: `Release`. Unique files total: 34.7 MB uncompressed.

| File | Original name | Bytes | Download bytes (.gz) | SHA-256 | URL |
| --- | --- | ---: | ---: | --- | --- |
| `en-pt/model.bin` | `model.enpt.intgemm.alphas.bin.gz` | 31561787 | 23340019 | `07892fd2544ee79dcb643615d8f2debb9793fae16842e87c328e27a3dd26a770` (matches registry hash) | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-pt/retrain_hr_fix_names_Vnb0RUXTTd67hR-oLHM3eg/exported/model.enpt.intgemm.alphas.bin.gz |
| `en-pt/vocab.src.spm` | `vocab.enpt.spm.gz` | 816726 | 408686 | `d9f46182823d5bbc84201252b2dfcac28f63e561f0ec827ed858f241864c9def` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-pt/retrain_hr_fix_names_Vnb0RUXTTd67hR-oLHM3eg/exported/vocab.enpt.spm.gz |
| `en-pt/vocab.trg.spm` | `vocab.enpt.spm.gz` | 816726 | 408686 | `d9f46182823d5bbc84201252b2dfcac28f63e561f0ec827ed858f241864c9def` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-pt/retrain_hr_fix_names_Vnb0RUXTTd67hR-oLHM3eg/exported/vocab.enpt.spm.gz |
| `en-pt/lex.bin` | `lex.50.50.enpt.s2t.bin.gz` | 3970340 | 2117608 | `ccb4c31c9e1899d77a200e71a86958e6ef6c8649627d0bbf3f873b57d9f236bd` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-pt/retrain_hr_fix_names_Vnb0RUXTTd67hR-oLHM3eg/exported/lex.50.50.enpt.s2t.bin.gz |

`vocab.src.spm` and `vocab.trg.spm` are the same shared vocabulary file, stored twice.

## en-ru

Variant: `base`, release status: `Release Desktop`. Unique files total: 44.5 MB uncompressed.

| File | Original name | Bytes | Download bytes (.gz) | SHA-256 | URL |
| --- | --- | ---: | ---: | --- | --- |
| `en-ru/model.bin` | `model.enru.intgemm.alphas.bin.gz` | 42992955 | 30698731 | `0ef9a209c5edc46692750e7505b3695655b1c7c3ec73058b641201ef18c481ce` (matches registry hash) | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-ru/student_base_AYqN3ysXRp2EGkEqeaA5Rg/exported/model.enru.intgemm.alphas.bin.gz |
| `en-ru/vocab.src.spm` | `vocab.enru.spm.gz` | 904455 | 419005 | `56ee63e14e8cb926c394242adc3ed7cc602644c3d33058cff2ce2959d52a6258` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-ru/student_base_AYqN3ysXRp2EGkEqeaA5Rg/exported/vocab.enru.spm.gz |
| `en-ru/vocab.trg.spm` | `vocab.enru.spm.gz` | 904455 | 419005 | `56ee63e14e8cb926c394242adc3ed7cc602644c3d33058cff2ce2959d52a6258` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-ru/student_base_AYqN3ysXRp2EGkEqeaA5Rg/exported/vocab.enru.spm.gz |
| `en-ru/lex.bin` | `lex.50.50.enru.s2t.bin.gz` | 2768468 | 1348215 | `3587f93c10c1d457f874c2ba7ff4d5e2686fdaf7f3fd179cfefeacab3c6990b9` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-ru/student_base_AYqN3ysXRp2EGkEqeaA5Rg/exported/lex.50.50.enru.s2t.bin.gz |

`vocab.src.spm` and `vocab.trg.spm` are the same shared vocabulary file, stored twice.

## en-ja

Variant: `base-memory`, release status: `Release`. Unique files total: 47.3 MB uncompressed.

| File | Original name | Bytes | Download bytes (.gz) | SHA-256 | URL |
| --- | --- | ---: | ---: | --- | --- |
| `en-ja/model.bin` | `model.enja.intgemm.alphas.bin.gz` | 43849787 | 33052218 | `59ae659f9bb63e4f81f474fe3c03d3f4499434b5f9e779fab7c12a45f31fd562` (matches registry hash) | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-ja/llmaat_finetune10M_qe8_f2_ApiGGQIwTKuF9i_k3n9Q2Q/exported/model.enja.intgemm.alphas.bin.gz |
| `en-ja/vocab.src.spm` | `srcvocab.enja.spm.gz` | 796275 | 404352 | `970c98d174fc01e0339fbabbf45af36a4be3f26f819ec1a5ea1189f71e091889` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-ja/llmaat_finetune10M_qe8_f2_ApiGGQIwTKuF9i_k3n9Q2Q/exported/srcvocab.enja.spm.gz |
| `en-ja/vocab.trg.spm` | `trgvocab.enja.spm.gz` | 827144 | 431278 | `3b3d9f8f3a034d98d0a476f1794fa79c01e4e98a967ceb6777a66ba2d03ec1e1` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-ja/llmaat_finetune10M_qe8_f2_ApiGGQIwTKuF9i_k3n9Q2Q/exported/trgvocab.enja.spm.gz |
| `en-ja/lex.bin` | `lex.50.50.enja.s2t.bin.gz` | 4128360 | 2341409 | `edfb7eb47b98a2689b804ab3614c31b24f1257aa54b1154da3d85e1ae8152d9f` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-ja/llmaat_finetune10M_qe8_f2_ApiGGQIwTKuF9i_k3n9Q2Q/exported/lex.50.50.enja.s2t.bin.gz |

## en-zh

Variant: `base-memory`, release status: `Release`. Unique files total: 47.6 MB uncompressed.

| File | Original name | Bytes | Download bytes (.gz) | SHA-256 | URL |
| --- | --- | ---: | ---: | --- | --- |
| `en-zh/model.bin` | `model.enzh.intgemm.alphas.bin.gz` | 43849787 | 33375922 | `4e5accc141373565ddc8fa1565bceaa8d0c3482a82cab8131c719ebcc6c2157c` (matches registry hash) | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-zh/llmaat_finetune10M_qe8_f2_ByQcSxGXQRqGi-UTxYE43g/exported/model.enzh.intgemm.alphas.bin.gz |
| `en-zh/vocab.src.spm` | `srcvocab.enzh.spm.gz` | 806952 | 407784 | `bd9b65504acc6d9726dd281f7defc2adb7c2c22d0688fe2f84697de25197c8c5` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-zh/llmaat_finetune10M_qe8_f2_ByQcSxGXQRqGi-UTxYE43g/exported/srcvocab.enzh.spm.gz |
| `en-zh/vocab.trg.spm` | `trgvocab.enzh.spm.gz` | 772004 | 425748 | `aded6993c36e440284d11cec3f6b8aef9c0e43188a772d80be342a713adf223d` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-zh/llmaat_finetune10M_qe8_f2_ByQcSxGXQRqGi-UTxYE43g/exported/trgvocab.enzh.spm.gz |
| `en-zh/lex.bin` | `lex.50.50.enzh.s2t.bin.gz` | 4485184 | 2536039 | `8575d8daa10e2dbff316dcdf8e1ce475357bcc2c92bdc63b736a2d5add22f681` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-zh/llmaat_finetune10M_qe8_f2_ByQcSxGXQRqGi-UTxYE43g/exported/lex.50.50.enzh.s2t.bin.gz |

## en-es

Variant: `base-memory`, release status: `Release`. Unique files total: 34.9 MB uncompressed.

| File | Original name | Bytes | Download bytes (.gz) | SHA-256 | URL |
| --- | --- | ---: | ---: | --- | --- |
| `en-es/model.bin` | `model.enes.intgemm.alphas.bin.gz` | 31561787 | 22698792 | `3b1c399511c01c84c36fae5c0524df44096288efdc8236e182b5c97d7ad2244c` (matches registry hash) | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-es/retrain_hr_fix_names_CUAEXUHoQum_cFqh-ZAryw/exported/model.enes.intgemm.alphas.bin.gz |
| `en-es/vocab.src.spm` | `vocab.enes.spm.gz` | 816054 | 409312 | `5ae254fa9b15aa182e70fd2a6186b1333c63a29a48043a9224c6aa4fcac058ad` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-es/retrain_hr_fix_names_CUAEXUHoQum_cFqh-ZAryw/exported/vocab.enes.spm.gz |
| `en-es/vocab.trg.spm` | `vocab.enes.spm.gz` | 816054 | 409312 | `5ae254fa9b15aa182e70fd2a6186b1333c63a29a48043a9224c6aa4fcac058ad` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-es/retrain_hr_fix_names_CUAEXUHoQum_cFqh-ZAryw/exported/vocab.enes.spm.gz |
| `en-es/lex.bin` | `lex.50.50.enes.s2t.bin.gz` | 4198436 | 2265250 | `7d51237c0a07027dcd61643cfbbb0f8c48597d19907ef53d2cae9d6bec2cf25c` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-es/retrain_hr_fix_names_CUAEXUHoQum_cFqh-ZAryw/exported/lex.50.50.enes.s2t.bin.gz |

`vocab.src.spm` and `vocab.trg.spm` are the same shared vocabulary file, stored twice.

## en-ko

Variant: `base`, release status: `Release Desktop`. Unique files total: 64.5 MB uncompressed.

| File | Original name | Bytes | Download bytes (.gz) | SHA-256 | URL |
| --- | --- | ---: | ---: | --- | --- |
| `en-ko/model.bin` | `model.enko.intgemm.alphas.bin.gz` | 59504955 | 45488445 | `1c310a79b61b8824b2eb26b045db043d92722f3e66ea06998f7c89f48da9f6bc` (matches registry hash) | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-ko/cjk_hplt2_Fzrv_XPwTs6KVNkktUeuOA/exported/model.enko.intgemm.alphas.bin.gz |
| `en-ko/vocab.src.spm` | `vocab.enko.spm.gz` | 1406926 | 706904 | `709bf0e425345e0e92ce41ed84348a1296a2107c92bdb6624404450ffecbd1f9` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-ko/cjk_hplt2_Fzrv_XPwTs6KVNkktUeuOA/exported/vocab.enko.spm.gz |
| `en-ko/vocab.trg.spm` | `vocab.enko.spm.gz` | 1406926 | 706904 | `709bf0e425345e0e92ce41ed84348a1296a2107c92bdb6624404450ffecbd1f9` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-ko/cjk_hplt2_Fzrv_XPwTs6KVNkktUeuOA/exported/vocab.enko.spm.gz |
| `en-ko/lex.bin` | `lex.50.50.enko.s2t.bin.gz` | 6676356 | 3697379 | `7734265822ce315c72334ad538e698ab3900ab8e8f04bd43768d0aecad6b6df7` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-ko/cjk_hplt2_Fzrv_XPwTs6KVNkktUeuOA/exported/lex.50.50.enko.s2t.bin.gz |

`vocab.src.spm` and `vocab.trg.spm` are the same shared vocabulary file, stored twice.

## en-it

Variant: `base-memory`, release status: `Release`. Unique files total: 34.8 MB uncompressed.

| File | Original name | Bytes | Download bytes (.gz) | SHA-256 | URL |
| --- | --- | ---: | ---: | --- | --- |
| `en-it/model.bin` | `model.enit.intgemm.alphas.bin.gz` | 31561787 | 23892889 | `248f47568788ecc351da7e5e07064d4153b4f71e011364ae2c931ffeec4d1cc2` (matches registry hash) | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-it/retrain_hr_fix_names_GPSr_u8PSmC9fOx1ZDCHoA/exported/model.enit.intgemm.alphas.bin.gz |
| `en-it/vocab.src.spm` | `vocab.enit.spm.gz` | 812724 | 407598 | `3ef0211d4ae6db21440892f180f2019fe2bfc110a330ffa9d2eca9665e4f2bc5` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-it/retrain_hr_fix_names_GPSr_u8PSmC9fOx1ZDCHoA/exported/vocab.enit.spm.gz |
| `en-it/vocab.trg.spm` | `vocab.enit.spm.gz` | 812724 | 407598 | `3ef0211d4ae6db21440892f180f2019fe2bfc110a330ffa9d2eca9665e4f2bc5` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-it/retrain_hr_fix_names_GPSr_u8PSmC9fOx1ZDCHoA/exported/vocab.enit.spm.gz |
| `en-it/lex.bin` | `lex.50.50.enit.s2t.bin.gz` | 4133192 | 2209348 | `8b21914804625b2777dae7fdb636eb78f02a3eb8b7bceaa50f29ac740961da93` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-it/retrain_hr_fix_names_GPSr_u8PSmC9fOx1ZDCHoA/exported/lex.50.50.enit.s2t.bin.gz |

`vocab.src.spm` and `vocab.trg.spm` are the same shared vocabulary file, stored twice.

## ru-en

Variant: `base-memory`, release status: `Release`. Unique files total: 35.2 MB uncompressed.

| File | Original name | Bytes | Download bytes (.gz) | SHA-256 | URL |
| --- | --- | ---: | ---: | --- | --- |
| `ru-en/model.bin` | `model.ruen.intgemm.alphas.bin.gz` | 31561787 | 22805722 | `aa0efa194b3dbd2da129ba0b8db8ef139126cb0914e57072f62061294746f1e2` (matches registry hash) | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/ru-en/next26_RSpwfHrcSUC_rKTnhOEXzw/exported/model.ruen.intgemm.alphas.bin.gz |
| `ru-en/vocab.src.spm` | `vocab.ruen.spm.gz` | 952371 | 441622 | `de8af5f87e231ee4016cec4bb482e6b584cb1ca34dcb624fc7b8398f25bb35df` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/ru-en/next26_RSpwfHrcSUC_rKTnhOEXzw/exported/vocab.ruen.spm.gz |
| `ru-en/vocab.trg.spm` | `vocab.ruen.spm.gz` | 952371 | 441622 | `de8af5f87e231ee4016cec4bb482e6b584cb1ca34dcb624fc7b8398f25bb35df` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/ru-en/next26_RSpwfHrcSUC_rKTnhOEXzw/exported/vocab.ruen.spm.gz |
| `ru-en/lex.bin` | `lex.50.50.ruen.s2t.bin.gz` | 4397908 | 2139703 | `c944e753f298bbdf6506388de7257fb48cbd12c83e2807e2c284fc323771895b` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/ru-en/next26_RSpwfHrcSUC_rKTnhOEXzw/exported/lex.50.50.ruen.s2t.bin.gz |

`vocab.src.spm` and `vocab.trg.spm` are the same shared vocabulary file, stored twice.

## zh-en

Variant: `base`, release status: `Release Desktop`. Unique files total: 66.8 MB uncompressed.

| File | Original name | Bytes | Download bytes (.gz) | SHA-256 | URL |
| --- | --- | ---: | ---: | --- | --- |
| `zh-en/model.bin` | `model.zhen.intgemm.alphas.bin.gz` | 59504955 | 44369188 | `3535442962ec8f4a553cc19b206befcac689ee9cddaea44fa91e21527fc30ac2` (matches registry hash) | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/zh-en/cjk_icu_base_LQeOIbF7Sbq3XA8lsRPotw/exported/model.zhen.intgemm.alphas.bin.gz |
| `zh-en/vocab.src.spm` | `vocab.zhen.spm.gz` | 1359697 | 738862 | `dff594318ab7d8b7b60b844ab98ebe6b932ae8045fab15235404c787715965b3` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/zh-en/cjk_icu_base_LQeOIbF7Sbq3XA8lsRPotw/exported/vocab.zhen.spm.gz |
| `zh-en/vocab.trg.spm` | `vocab.zhen.spm.gz` | 1359697 | 738862 | `dff594318ab7d8b7b60b844ab98ebe6b932ae8045fab15235404c787715965b3` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/zh-en/cjk_icu_base_LQeOIbF7Sbq3XA8lsRPotw/exported/vocab.zhen.spm.gz |
| `zh-en/lex.bin` | `lex.50.50.zhen.s2t.bin.gz` | 9220016 | 4824122 | `cdcad3592dc2bc4676c34c4d37203f7649ee989195cf083cbb60f1ea011f976b` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/zh-en/cjk_icu_base_LQeOIbF7Sbq3XA8lsRPotw/exported/lex.50.50.zhen.s2t.bin.gz |

`vocab.src.spm` and `vocab.trg.spm` are the same shared vocabulary file, stored twice.

## ko-en

Variant: `base`, release status: `Release Desktop`. Unique files total: 66.3 MB uncompressed.

| File | Original name | Bytes | Download bytes (.gz) | SHA-256 | URL |
| --- | --- | ---: | ---: | --- | --- |
| `ko-en/model.bin` | `model.koen.intgemm.alphas.bin.gz` | 59504955 | 43140465 | `1c902d6f7a8d7e3efe6ff4f7d4960a369957bca4ce2ce4a6e8572c231d525090` (matches registry hash) | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/ko-en/cjk_icu_base_BnKgBdd0Rzq87oUYN3L9-A/exported/model.koen.intgemm.alphas.bin.gz |
| `ko-en/vocab.src.spm` | `vocab.koen.spm.gz` | 1410063 | 706864 | `1c72b740ab793cdc3a8f16913dd6b4e806c77421077dd2d85edeb7be38418598` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/ko-en/cjk_icu_base_BnKgBdd0Rzq87oUYN3L9-A/exported/vocab.koen.spm.gz |
| `ko-en/vocab.trg.spm` | `vocab.koen.spm.gz` | 1410063 | 706864 | `1c72b740ab793cdc3a8f16913dd6b4e806c77421077dd2d85edeb7be38418598` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/ko-en/cjk_icu_base_BnKgBdd0Rzq87oUYN3L9-A/exported/vocab.koen.spm.gz |
| `ko-en/lex.bin` | `lex.50.50.koen.s2t.bin.gz` | 8617080 | 4380580 | `471cd980c4ba08c240246f9361f64eb5d627848a135b5731d665f9efaa1e26ae` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/ko-en/cjk_icu_base_BnKgBdd0Rzq87oUYN3L9-A/exported/lex.50.50.koen.s2t.bin.gz |

`vocab.src.spm` and `vocab.trg.spm` are the same shared vocabulary file, stored twice.

## ja-en

Variant: `base`, release status: `Release Desktop`. Unique files total: 67.0 MB uncompressed.

| File | Original name | Bytes | Download bytes (.gz) | SHA-256 | URL |
| --- | --- | ---: | ---: | --- | --- |
| `ja-en/model.bin` | `model.jaen.intgemm.alphas.bin.gz` | 59504955 | 43084737 | `a9bf800679bba570520e1161d7b4fbfcb957add32ca35812134add85689752ad` (matches registry hash) | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/ja-en/cjk_icu_base_U4VUAW3STh-bF0Sr-dX69g/exported/model.jaen.intgemm.alphas.bin.gz |
| `ja-en/vocab.src.spm` | `vocab.jaen.spm.gz` | 1443222 | 746616 | `5cb217758bae05877bb3f0c2f612e4e7c1e4cb03c10db11f4a47098d7ae62919` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/ja-en/cjk_icu_base_U4VUAW3STh-bF0Sr-dX69g/exported/vocab.jaen.spm.gz |
| `ja-en/vocab.trg.spm` | `vocab.jaen.spm.gz` | 1443222 | 746616 | `5cb217758bae05877bb3f0c2f612e4e7c1e4cb03c10db11f4a47098d7ae62919` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/ja-en/cjk_icu_base_U4VUAW3STh-bF0Sr-dX69g/exported/vocab.jaen.spm.gz |
| `ja-en/lex.bin` | `lex.50.50.jaen.s2t.bin.gz` | 9346816 | 4819431 | `8f858a72fcbaa476c582577b04d6f5f89d645d2335b0b4a794c2706d4b1f75ff` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/ja-en/cjk_icu_base_U4VUAW3STh-bF0Sr-dX69g/exported/lex.50.50.jaen.s2t.bin.gz |

`vocab.src.spm` and `vocab.trg.spm` are the same shared vocabulary file, stored twice.

## es-en

Variant: `base-memory`, release status: `Release`. Unique files total: 35.3 MB uncompressed.

| File | Original name | Bytes | Download bytes (.gz) | SHA-256 | URL |
| --- | --- | ---: | ---: | --- | --- |
| `es-en/model.bin` | `model.esen.intgemm.alphas.bin.gz` | 31561787 | 23288494 | `4aed7734152ae0045d1a69ae49c86cfda18f53c61f90e95e1d1de1c7c7c3b033` (matches registry hash) | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/es-en/retrain_hr_HbNjJ60BTwmVTbhfFxuduA/exported/model.esen.intgemm.alphas.bin.gz |
| `es-en/vocab.src.spm` | `vocab.esen.spm.gz` | 816054 | 409312 | `5ae254fa9b15aa182e70fd2a6186b1333c63a29a48043a9224c6aa4fcac058ad` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/es-en/retrain_hr_HbNjJ60BTwmVTbhfFxuduA/exported/vocab.esen.spm.gz |
| `es-en/vocab.trg.spm` | `vocab.esen.spm.gz` | 816054 | 409312 | `5ae254fa9b15aa182e70fd2a6186b1333c63a29a48043a9224c6aa4fcac058ad` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/es-en/retrain_hr_HbNjJ60BTwmVTbhfFxuduA/exported/vocab.esen.spm.gz |
| `es-en/lex.bin` | `lex.50.50.esen.s2t.bin.gz` | 4636248 | 2543246 | `e2610211d3b9577d012638fe7e7e74ed7b4b708ce96b9e792e67c282a6492daa` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/es-en/retrain_hr_HbNjJ60BTwmVTbhfFxuduA/exported/lex.50.50.esen.s2t.bin.gz |

`vocab.src.spm` and `vocab.trg.spm` are the same shared vocabulary file, stored twice.

## pt-en

Variant: `base-memory`, release status: `Release`. Unique files total: 35.3 MB uncompressed.

| File | Original name | Bytes | Download bytes (.gz) | SHA-256 | URL |
| --- | --- | ---: | ---: | --- | --- |
| `pt-en/model.bin` | `model.pten.intgemm.alphas.bin.gz` | 31561787 | 22700409 | `7b854f1ec5a485dd33efd7c1bc01dd7d5a57f566957c5e47722af333f0ce9157` (matches registry hash) | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/pt-en/retrain_hr_drxrs5bGSsOWvfK9lyZISw/exported/model.pten.intgemm.alphas.bin.gz |
| `pt-en/vocab.src.spm` | `vocab.pten.spm.gz` | 816726 | 408686 | `d9f46182823d5bbc84201252b2dfcac28f63e561f0ec827ed858f241864c9def` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/pt-en/retrain_hr_drxrs5bGSsOWvfK9lyZISw/exported/vocab.pten.spm.gz |
| `pt-en/vocab.trg.spm` | `vocab.pten.spm.gz` | 816726 | 408686 | `d9f46182823d5bbc84201252b2dfcac28f63e561f0ec827ed858f241864c9def` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/pt-en/retrain_hr_drxrs5bGSsOWvfK9lyZISw/exported/vocab.pten.spm.gz |
| `pt-en/lex.bin` | `lex.50.50.pten.s2t.bin.gz` | 4634492 | 2487847 | `2685d8b6530be92a4db4cc61f15a097eb114552be15cb6c1699e9d2d99d24470` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/pt-en/retrain_hr_drxrs5bGSsOWvfK9lyZISw/exported/lex.50.50.pten.s2t.bin.gz |

`vocab.src.spm` and `vocab.trg.spm` are the same shared vocabulary file, stored twice.

## it-en

Variant: `base-memory`, release status: `Release`. Unique files total: 35.4 MB uncompressed.

| File | Original name | Bytes | Download bytes (.gz) | SHA-256 | URL |
| --- | --- | ---: | ---: | --- | --- |
| `it-en/model.bin` | `model.iten.intgemm.alphas.bin.gz` | 31561787 | 23301774 | `21b70978ce2f3b4da7a06b5de86a09abe3acd30b9eee1b2ebb3582b9bad790bf` (matches registry hash) | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/it-en/retrain_hr_d1nPDwVeSD6t-HdtWA4xNg/exported/model.iten.intgemm.alphas.bin.gz |
| `it-en/vocab.src.spm` | `vocab.iten.spm.gz` | 812724 | 407598 | `3ef0211d4ae6db21440892f180f2019fe2bfc110a330ffa9d2eca9665e4f2bc5` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/it-en/retrain_hr_d1nPDwVeSD6t-HdtWA4xNg/exported/vocab.iten.spm.gz |
| `it-en/vocab.trg.spm` | `vocab.iten.spm.gz` | 812724 | 407598 | `3ef0211d4ae6db21440892f180f2019fe2bfc110a330ffa9d2eca9665e4f2bc5` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/it-en/retrain_hr_d1nPDwVeSD6t-HdtWA4xNg/exported/vocab.iten.spm.gz |
| `it-en/lex.bin` | `lex.50.50.iten.s2t.bin.gz` | 4713616 | 2532929 | `0700d6d70b30490e68ff9deca0b45b80310745b491855bde3a13e1692d0cbce1` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/it-en/retrain_hr_d1nPDwVeSD6t-HdtWA4xNg/exported/lex.50.50.iten.s2t.bin.gz |

`vocab.src.spm` and `vocab.trg.spm` are the same shared vocabulary file, stored twice.

## en-de

Variant: `base-memory`, release status: `Release`. Unique files total: 35.0 MB uncompressed.

| File | Original name | Bytes | Download bytes (.gz) | SHA-256 | URL |
| --- | --- | ---: | ---: | --- | --- |
| `en-de/model.bin` | `model.ende.intgemm.alphas.bin.gz` | 31561787 | 22992073 | `8df29d9494d19f47fd5d97c6a73474c6f657e9f81c1a607c431d02befdf3810f` (matches registry hash) | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-de/retrain_hr_fix_names_SCgGhxUPQ2WAECHLRtzrMg/exported/model.ende.intgemm.alphas.bin.gz |
| `en-de/vocab.src.spm` | `vocab.ende.spm.gz` | 810073 | 413879 | `69f730becafa48e3bb2c244eab66456877c08959a02f2bd5519b5a3088b62f9c` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-de/retrain_hr_fix_names_SCgGhxUPQ2WAECHLRtzrMg/exported/vocab.ende.spm.gz |
| `en-de/vocab.trg.spm` | `vocab.ende.spm.gz` | 810073 | 413879 | `69f730becafa48e3bb2c244eab66456877c08959a02f2bd5519b5a3088b62f9c` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-de/retrain_hr_fix_names_SCgGhxUPQ2WAECHLRtzrMg/exported/vocab.ende.spm.gz |
| `en-de/lex.bin` | `lex.50.50.ende.s2t.bin.gz` | 4347672 | 2314750 | `7ed39f1cffbd68a27ddf05bbfe068de2060f1d7e69f1a20e27ae923551dd7393` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-de/retrain_hr_fix_names_SCgGhxUPQ2WAECHLRtzrMg/exported/lex.50.50.ende.s2t.bin.gz |

`vocab.src.spm` and `vocab.trg.spm` are the same shared vocabulary file, stored twice.

## de-en

Variant: `base-memory`, release status: `Release`. Unique files total: 35.6 MB uncompressed.

| File | Original name | Bytes | Download bytes (.gz) | SHA-256 | URL |
| --- | --- | ---: | ---: | --- | --- |
| `de-en/model.bin` | `model.deen.intgemm.alphas.bin.gz` | 31561787 | 22403755 | `3e6f7c2c2425d10824797270b382bee718ff34af2cab9308841c82ca46dc6f20` (matches registry hash) | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/de-en/retrain_hr2_WZOW24i4QJmIib61LeHfwg/exported/model.deen.intgemm.alphas.bin.gz |
| `de-en/vocab.src.spm` | `vocab.deen.spm.gz` | 810073 | 413879 | `69f730becafa48e3bb2c244eab66456877c08959a02f2bd5519b5a3088b62f9c` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/de-en/retrain_hr2_WZOW24i4QJmIib61LeHfwg/exported/vocab.deen.spm.gz |
| `de-en/vocab.trg.spm` | `vocab.deen.spm.gz` | 810073 | 413879 | `69f730becafa48e3bb2c244eab66456877c08959a02f2bd5519b5a3088b62f9c` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/de-en/retrain_hr2_WZOW24i4QJmIib61LeHfwg/exported/vocab.deen.spm.gz |
| `de-en/lex.bin` | `lex.50.50.deen.s2t.bin.gz` | 4945796 | 2626658 | `113b98460468360cca68c042e1cddf49c4e1931cbb975ed04349c9a3bd607010` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/de-en/retrain_hr2_WZOW24i4QJmIib61LeHfwg/exported/lex.50.50.deen.s2t.bin.gz |

`vocab.src.spm` and `vocab.trg.spm` are the same shared vocabulary file, stored twice.

## en-fr

Variant: `base-memory`, release status: `Release`. Unique files total: 35.0 MB uncompressed.

| File | Original name | Bytes | Download bytes (.gz) | SHA-256 | URL |
| --- | --- | ---: | ---: | --- | --- |
| `en-fr/model.bin` | `model.enfr.intgemm.alphas.bin.gz` | 31561787 | 23045432 | `6322e296d4fecfe395a8d5723da4ec37ecbe6d7613bb1dfcf4b28e2a47498b68` (matches registry hash) | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-fr/retrain_hr_NLIxDbE1TBGyOTI-zwZagw/exported/model.enfr.intgemm.alphas.bin.gz |
| `en-fr/vocab.src.spm` | `vocab.enfr.spm.gz` | 814404 | 409706 | `783abf3abe075afdf8d85d233994bef2c3a064e935ab1bed946820aff6ac002a` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-fr/retrain_hr_NLIxDbE1TBGyOTI-zwZagw/exported/vocab.enfr.spm.gz |
| `en-fr/vocab.trg.spm` | `vocab.enfr.spm.gz` | 814404 | 409706 | `783abf3abe075afdf8d85d233994bef2c3a064e935ab1bed946820aff6ac002a` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-fr/retrain_hr_NLIxDbE1TBGyOTI-zwZagw/exported/vocab.enfr.spm.gz |
| `en-fr/lex.bin` | `lex.50.50.enfr.s2t.bin.gz` | 4372936 | 2297334 | `2585ed98d3af0bc949865aedeb390493d591f56870814376e73e4144c41ed059` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-fr/retrain_hr_NLIxDbE1TBGyOTI-zwZagw/exported/lex.50.50.enfr.s2t.bin.gz |

`vocab.src.spm` and `vocab.trg.spm` are the same shared vocabulary file, stored twice.

## fr-en

Variant: `base-memory`, release status: `Release`. Unique files total: 35.5 MB uncompressed.

| File | Original name | Bytes | Download bytes (.gz) | SHA-256 | URL |
| --- | --- | ---: | ---: | --- | --- |
| `fr-en/model.bin` | `model.fren.intgemm.alphas.bin.gz` | 31561787 | 23175075 | `15f997bc0d13808b0b0fbd0786e684a3c8a52adcd8071844b76123fdacbf2b90` (matches registry hash) | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/fr-en/retrain_hr_EFgIftH_RrCyzl5gjemVNg/exported/model.fren.intgemm.alphas.bin.gz |
| `fr-en/vocab.src.spm` | `vocab.fren.spm.gz` | 814404 | 409706 | `783abf3abe075afdf8d85d233994bef2c3a064e935ab1bed946820aff6ac002a` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/fr-en/retrain_hr_EFgIftH_RrCyzl5gjemVNg/exported/vocab.fren.spm.gz |
| `fr-en/vocab.trg.spm` | `vocab.fren.spm.gz` | 814404 | 409706 | `783abf3abe075afdf8d85d233994bef2c3a064e935ab1bed946820aff6ac002a` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/fr-en/retrain_hr_EFgIftH_RrCyzl5gjemVNg/exported/vocab.fren.spm.gz |
| `fr-en/lex.bin` | `lex.50.50.fren.s2t.bin.gz` | 4824120 | 2649934 | `87c6752ea908f5f0347c10ac0cf7d80d9c2f4f20c81c90168f3e8230b56d4440` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/fr-en/retrain_hr_EFgIftH_RrCyzl5gjemVNg/exported/lex.50.50.fren.s2t.bin.gz |

`vocab.src.spm` and `vocab.trg.spm` are the same shared vocabulary file, stored twice.

## en-pl

Variant: `base-memory`, release status: `Release`. Unique files total: 34.3 MB uncompressed.

| File | Original name | Bytes | Download bytes (.gz) | SHA-256 | URL |
| --- | --- | ---: | ---: | --- | --- |
| `en-pl/model.bin` | `model.enpl.intgemm.alphas.bin.gz` | 31561787 | 22577447 | `b0b59716bcc8f46b8dc6ab5c32a2732acaad42a5a6d9ae9b472526a1bb0d71d4` (matches registry hash) | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-pl/retrain_hr_fix_names_YmTlfuUsSKCbUp75UXaUuw/exported/model.enpl.intgemm.alphas.bin.gz |
| `en-pl/vocab.src.spm` | `vocab.enpl.spm.gz` | 821612 | 413194 | `2000f182efa8ce5f69bc3f9e574666b5bc2c0af684eedd32f69d15aa9021ea85` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-pl/retrain_hr_fix_names_YmTlfuUsSKCbUp75UXaUuw/exported/vocab.enpl.spm.gz |
| `en-pl/vocab.trg.spm` | `vocab.enpl.spm.gz` | 821612 | 413194 | `2000f182efa8ce5f69bc3f9e574666b5bc2c0af684eedd32f69d15aa9021ea85` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-pl/retrain_hr_fix_names_YmTlfuUsSKCbUp75UXaUuw/exported/vocab.enpl.spm.gz |
| `en-pl/lex.bin` | `lex.50.50.enpl.s2t.bin.gz` | 3540052 | 1874327 | `d7d7b364673f633763c9f8f2e8ee9c7a184e92f4086e8b84abe870a2a8dbe5d5` | https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/en-pl/retrain_hr_fix_names_YmTlfuUsSKCbUp75UXaUuw/exported/lex.50.50.enpl.s2t.bin.gz |

`vocab.src.spm` and `vocab.trg.spm` are the same shared vocabulary file, stored twice.
