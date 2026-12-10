// tests/test_main.c — host test suite entry point.
//
// Each tests/test_*.c exposes `int test_<name>(void)` returning the number of
// failed assertions. The suite exits non-zero if any test fails.

#include <stdio.h>
#include <string.h>

int g_test_failures = 0;
int g_test_assertions = 0;
int g_test_cases = 0;

int test_hands(void);
int test_rng(void);
int test_pricing(void);
int test_save(void);
int test_cashout(void);
int test_scoring(void);
int test_spectrals(void);
int test_jokers(void);
int test_blinds(void);
int test_vouchers(void);
int test_tags(void);
int test_decks(void);
int test_stakes(void);
int test_audio(void);
int test_flow(void);
int test_music(void);
int test_format(void);
int test_game(void);
int test_robust(void);
int test_reorder(void);
int test_persist(void);
int test_audit(void);
int test_popups(void);
int test_jokers_extra(void);
int test_texcache(void);
int test_challenges(void);
int test_challenge_wiring(void);
int test_challenge_rules(void);

static const struct
{
    const char *name;
    int (*run)(void);
} SUITES[] = {
    { "hands", test_hands },
    { "rng", test_rng },
    { "pricing", test_pricing },
    { "save", test_save },
    { "cashout", test_cashout },
    { "scoring", test_scoring },
    { "spectrals", test_spectrals },
    { "jokers", test_jokers },
    { "blinds", test_blinds },
    { "vouchers", test_vouchers },
    { "tags", test_tags },
    { "decks", test_decks },
    { "stakes", test_stakes },
    { "audio", test_audio },
    { "flow", test_flow },
    { "music", test_music },
    { "format", test_format },
    { "game", test_game },
    { "robust", test_robust },
    { "reorder", test_reorder },
    { "persist", test_persist },
    { "audit", test_audit },
    { "popups", test_popups },
    { "jokers_extra", test_jokers_extra },
    { "texcache", test_texcache },
    { "challenges", test_challenges },
    { "challenge_wiring", test_challenge_wiring },
    { "challenge_rules", test_challenge_rules },
};

int main(int argc, char **argv)
{
    const int suite_count = (int)(sizeof(SUITES) / sizeof(SUITES[0]));
    int failures = 0, failed_suites = 0;

    // optional argument: run only the named suite
    const char *only = argc > 1 ? argv[1] : NULL;
    int ran = 0;

    for (int i = 0; i < suite_count; i++)
    {
        if (only && strcmp(only, SUITES[i].name) != 0) continue;

        int before_assertions = g_test_assertions, before_cases = g_test_cases;
        int f = SUITES[i].run();
        printf("SUITE %-12s %s  cases=%d assertions=%d\n", SUITES[i].name, f ? "FAIL" : "PASS",
               g_test_cases - before_cases, g_test_assertions - before_assertions);
        failures += f;
        if (f) failed_suites++;
        ran++;
    }

    if (ran == 0)
    {
        printf("no such suite: %s\n", only);
        return 2;
    }

    printf("TOTAL suites=%d failed_suites=%d cases=%d assertions=%d failures=%d\n",
           ran, failed_suites, g_test_cases, g_test_assertions, failures);

    if (failures == 0)
    {
        printf("ALL TESTS PASSED\n");
        return 0;
    }

    printf("%d TEST FAILURE(S)\n", failures);
    return 1;
}
