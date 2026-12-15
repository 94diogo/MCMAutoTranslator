/* MCM Auto Translator - translation engine C API.
 *
 * Thin C wrapper around Mozilla's Firefox Translations inference engine
 * (bergamot-translator + Marian, https://github.com/mozilla/translations, MPL-2.0 / MIT).
 *
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
 */
#ifndef MCMAT_TRANSLATOR_H
#define MCMAT_TRANSLATOR_H

#ifdef MCMAT_BUILD_DLL
#define MCMAT_API __declspec(dllexport)
#else
#define MCMAT_API __declspec(dllimport)
#endif

#ifdef __cplusplus
extern "C" {
#endif
typedef struct mcmat_model mcmat_model;
/* All strings UTF-8. Paths may contain non-ASCII characters. vocab_trg may equal vocab_src. shortlist may be NULL.
 * Returns NULL on failure and writes a message to err. */
MCMAT_API mcmat_model* mcmat_load(const char* model_path, const char* vocab_src_path, const char* vocab_trg_path,
                                  const char* shortlist_path, char* err, int errlen);
/* Translates `count` independent short texts. outputs[i] receives a heap string to release with mcmat_free.
 * Blocking; runs on the calling thread; never uses more than one CPU core.
 * Returns 0 on success, non-zero on failure (err filled; outputs untouched/NULL). */
MCMAT_API int mcmat_translate(mcmat_model* m, const char* const* inputs, int count, char** outputs, char* err,
                              int errlen);
MCMAT_API void mcmat_free(char* s);
MCMAT_API void mcmat_unload(mcmat_model* m);
MCMAT_API const char* mcmat_version(void);
#ifdef __cplusplus
}
#endif

#endif /* MCMAT_TRANSLATOR_H */
