/* The calendar and the clock: dates, and the quarterly rules running on the
 * first of January, April, July and October. */
#include <string.h>

#include "check.h"
#include "game.h"

static Game g;

void test_calendar(void) {
    char t[48];
    date_text(0, t, sizeof t);
    CHECK(strcmp(t, "1 January, year 1") == 0, "%s", t);
    date_text(58, t, sizeof t);
    CHECK(strcmp(t, "28 February, year 1") == 0, "%s", t);
    date_text(59, t, sizeof t);
    CHECK(strcmp(t, "1 March, year 1") == 0, "%s", t);
    date_text(364, t, sizeof t);
    CHECK(strcmp(t, "31 December, year 1") == 0, "%s", t);
    date_text(365 * 2 + 31 + 13, t, sizeof t);
    CHECK(strcmp(t, "14 February, year 3") == 0, "%s", t);
    quarter_text(6, t, sizeof t);
    CHECK(strcmp(t, "July to September, year 2") == 0, "%s", t);
    for (int q = 0; q < 12; q++) {
        Date d = date_of(quarter_day(q));
        CHECK(d.mday == 1 && d.month == q % 4 * 3 && d.year == q / 4 + 1, "quarter %d starts on %d/%d/%d", q, d.mday, d.month + 1, d.year);
    }

    /* Days pass; the quarter's rules run only on its first day, and turn counts quarters. */
    game_new(&g, 7);
    int ran = 0;
    for (int k = 0; k < 2 * DAYS_PER_YEAR && !g.over; k++) {
        bool quarter = advance_day(&g);
        g.event_count = 0;
        Date d = date_of(g.day);
        CHECK(quarter == (d.mday == 1 && d.month % 3 == 0), "day %d", g.day);
        ran += quarter;
        CHECK(g.turn == ran && quarter_day(g.turn) <= g.day && g.day < quarter_day(g.turn + 1), "turn %d on day %d", g.turn, g.day);
    }
    CHECK(ran == 8, "%d quarters in two years", ran);
    /* end_turn runs to the next quarter. */
    end_turn(&g);
    CHECK(g.turn == 9 && g.day == quarter_day(9), "turn %d day %d", g.turn, g.day);

    /* Playing the Weave, end_turn runs to the next year, and the year's report shows on the first of January. */
    game_new_campaign(&g, 7, CAMPAIGN_WEAVE);
    while (g.turn < 3 && !g.over) advance_day(&g), g.event_count = 0;
    CHECK(!g.play.has_log, "no report before the year is out");
    end_turn(&g);
    CHECK(g.turn == 4 && g.day == DAYS_PER_YEAR && g.play.has_log && g.play.log_count[WLOG_BODY] >= 2, "the year's report: turn %d day %d", g.turn, g.day);
}
