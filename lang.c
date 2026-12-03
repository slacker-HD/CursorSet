/* Hard-coded UI strings. No runtime resource loading. */
#include "main.h"
#include "lang.h"

#define LANG_STR(id, zh, en) zh,
static const WCHAR * const s_zh[LANG_TOTAL] = { LANG_LIST(LANG_STR) };
#undef LANG_STR

#define LANG_STR(id, zh, en) en,
static const WCHAR * const s_en[LANG_TOTAL] = { LANG_LIST(LANG_STR) };
#undef LANG_STR

const WCHAR *LangText(int id)
{
    if (id < 0 || id >= LANG_TOTAL)
        return s_zh[0];
    return g_app.cfg.lang == 1 ? s_en[id] : s_zh[id];
}
