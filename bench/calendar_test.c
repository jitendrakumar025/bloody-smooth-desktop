// Tests native/calendar.c with a calendar that has everything in it. Expects a computer in India, 5:30 ahead of UTC.
#include "../app/native/calendar.c"
HWND layer_window(void) { return NULL; }
DWORD web_page(const wchar_t *h, const wchar_t *p, char *b, size_t c, size_t *s) { (void)h; (void)p; (void)b; (void)c; (void)s; return 0; }
static char cal[] =
"BEGIN:VCALENDAR\r\nX-WR-CALNAME:Work\\, mine\r\n"
#define E(s) "BEGIN:VEVENT\r\n" s "END:VEVENT\r\n"
E("SUMMARY:utc\r\nDTSTART:20261229T200000Z\r\n")
E("SUMMARY:long na\r\n me\r\nDTSTART;VALUE=DATE:20261230\r\nDTEND;VALUE=DATE:20270102\r\nBEGIN:VALARM\r\nSUMMARY:alarm\r\nEND:VALARM\r\n")
E("SUMMARY:berlin\r\nDTSTART;TZID=Europe/Berlin:20270326T090000\r\nRRULE:FREQ=DAILY;COUNT=4\r\n")
E("SUMMARY:outlook\r\nDTSTART;TZID=\"W. Europe Standard Time\":20270104T090000\r\n")
E("UID:w\r\nSUMMARY:week\r\nDTSTART;TZID=Asia/Kolkata:20261207T100000\r\nRRULE:FREQ=WEEKLY;INTERVAL=2;BYDAY=MO,WE;UNTIL=20270106T043000Z\r\nEXDATE;TZID=Asia/Kolkata:20261223T100000\r\n")
E("UID:w\r\nSUMMARY:moved\r\nRECURRENCE-ID;TZID=Asia/Kolkata:20270104T100000\r\nDTSTART;TZID=Asia/Kolkata:20270105T110000\r\n")
E("SUMMARY:last friday\r\nDTSTART;VALUE=DATE:20261225\r\nRRULE:FREQ=MONTHLY;BYDAY=-1FR\r\n")
E("SUMMARY:first workday\r\nDTSTART;VALUE=DATE:20261201\r\nRRULE:FREQ=MONTHLY;BYDAY=MO,TU,WE,TH,FR;BYSETPOS=1\r\n")
E("SUMMARY:birthday\r\nDTSTART;VALUE=DATE:19900214\r\nRRULE:FREQ=YEARLY\r\n")
E("SUMMARY:old count\r\nDTSTART;VALUE=DATE:20261129\r\nRRULE:FREQ=DAILY;COUNT=4\r\n")
E("SUMMARY:gone\r\nSTATUS:CANCELLED\r\nDTSTART:20261229T200000Z\r\n")
"END:VCALENDAR\r\n";
static const char want[] =
"c\t0\t200\tWork, mine\n"
"p\t2026-12-30\t90\tutc\n"
"p\t2026-12-30\t-1\tlong name\np\t2026-12-31\t-1\tlong name\np\t2027-01-01\t-1\tlong name\n"
"p\t2027-03-26\t810\tberlin\np\t2027-03-27\t810\tberlin\np\t2027-03-28\t750\tberlin\np\t2027-03-29\t750\tberlin\n"
"p\t2027-01-04\t810\toutlook\n"
"p\t2026-12-07\t600\tweek\np\t2026-12-09\t600\tweek\np\t2026-12-21\t600\tweek\np\t2027-01-06\t600\tweek\n"
"p\t2027-01-05\t660\tmoved\n"
"p\t2026-12-25\t-1\tlast friday\np\t2027-01-29\t-1\tlast friday\np\t2027-02-26\t-1\tlast friday\np\t2027-03-26\t-1\tlast friday\n"
"p\t2026-12-01\t-1\tfirst workday\np\t2027-01-01\t-1\tfirst workday\np\t2027-02-01\t-1\tfirst workday\np\t2027-03-01\t-1\tfirst workday\n"
"p\t2027-02-14\t-1\tbirthday\n"
"p\t2026-12-01\t-1\told count\np\t2026-12-02\t-1\told count\n";
int main(void) {
    Text t = { 0 };
    char got[8000] = "";
    calendar_read(cal, day_of(2026, 12, 1), day_of(2027, 3, 31), 0, 200, &t);
    for (char *l = strtok(t.s, "\n"); l; l = strtok(NULL, "\n")) {
        int day, at, n, y, m, d;
        if (sscanf(l, "p\t%d\t%d\t%n", &day, &at, &n) == 2) { date_of(day, &y, &m, &d); sprintf(got + strlen(got), "p\t%04d-%02d-%02d\t%d\t%s\n", y, m, d, at, l + n); } else sprintf(got + strlen(got), "%s\n", l);
    }
    if (!strcmp(got, want)) { puts("calendar ok"); return 0; }
    printf("DIFFERENT, got:\n%s", got);
    return 1;
}
