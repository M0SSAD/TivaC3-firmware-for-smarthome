#include "app.h"
#include "bluetooth.h"
#include "timebase.h"
#include "relay.h"
#include "door.h"
#include "lm35.h"
#include "lcd.h" // For LCD
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>

#define TEMP_PERIOD_MS   1000U   // TEMP sent every second
#define DEFAULT_LIMIT_C  30      // used until the app sends LIMIT:n
#define LINE_MAX_LEN     64

typedef struct {
    bool    lamp_on;
    bool    plug_on;
    int32_t temp_x10;    // 0.1 degC units
    int32_t limit_c;     // whole degC
    bool    alarm_on;    // true while temp > limit
} AppState_t;

static AppState_t st;
static uint32_t   next_temp_ms;

// For LCD

static void Update_LCD_Temperature(void)
{
    char line[17];

    int32_t t = (st.temp_x10 < 0)
                ? 0 : st.temp_x10;

    int length;
    int i;

    if (!LCD_IsReady()) return;

    length = snprintf(line, sizeof(line),
                      "Temp: %ld.%ld C",
                      (long)(t / 10),
                      (long)(t % 10));

    if (length < 0) return;

    for (i = (length < 16) ? length : 16;
         i < 16; ++i) {
        line[i] = ' ';
    }

    line[16] = '\0';

    LCD_SetCursor(1U, 0U);
    LCD_WriteString(line);
}

/* To The App*/
static void Send_Temp(void) {
    char buf[24];
    int32_t t = (st.temp_x10 < 0) ? 0 : st.temp_x10;
    snprintf(buf, sizeof(buf), "TEMP:%ld.%ld", (long)(t / 10), (long)(t % 10)); // Ex: buf = TEMP:30.6
    BT_SendLine(buf);
}

static void Send_Alarm(void) {
    BT_SendLine(st.alarm_on ? "ALARM:1" : "ALARM:0");
}

static void Send_Door(void) {
    BT_SendLine(Door_IsOpen() ? "DOOR:OPEN" : "DOOR:CLOSED");
}

static void Send_Ack(const char *line) {         // "ACK:" + command received
    char buf[LINE_MAX_LEN + 8];
    snprintf(buf, sizeof(buf), "ACK:%s", line);
    BT_SendLine(buf);
}


// Alarm = temperature strictly above the limit; ALARM sent only on change.
static void Evaluate_Alarm(void) {
    bool alarm = (st.temp_x10 > (st.limit_c * 10));
    if (alarm != st.alarm_on) {
        st.alarm_on = alarm;
        Send_Alarm();
    }
}

// Optional sign followed by 1..5 digits only.
static bool Parse_WholeNumber(const char *s, int32_t *out) {
    bool neg = false;
    int digits = 0;
    int32_t v = 0;

    if (*s == '-')      { neg = true; s++; }
    else if (*s == '+') { s++; }

    while (*s >= '0' && *s <= '9') {
        if (++digits > 5) return false;
        v = v * 10 + (*s - '0');
        s++;
    }
    if (digits == 0 || *s != '\0') return false;
    *out = neg ? -v : v;
    return true;
}

static void Process_Line(const char *line) {
    if (line == NULL || line[0] == '\0') return;

    if (strcmp(line, "LAMP:1") == 0) { st.lamp_on = true;  Relay_SetLamp(true);  Send_Ack(line); return; }
    if (strcmp(line, "LAMP:0") == 0) { st.lamp_on = false; Relay_SetLamp(false); Send_Ack(line); return; }
    if (strcmp(line, "PLUG:1") == 0) { st.plug_on = true;  Relay_SetPlug(true);  Send_Ack(line); return; }
    if (strcmp(line, "PLUG:0") == 0) { st.plug_on = false; Relay_SetPlug(false); Send_Ack(line); return; }

    if (strncmp(line, "LIMIT:", 6) == 0) {
        int32_t v;
        if (Parse_WholeNumber(line + 6, &v)) {
            st.limit_c = v;
            Send_Ack(line);
            st.temp_x10 = LM35_ReadTenthsC();    // re-check right away
            Evaluate_Alarm();
            Update_LCD_Temperature();
        }
        return;
    }

    if (strcmp(line, "STATUS?") == 0) {
        st.temp_x10 = LM35_ReadTenthsC();
        st.alarm_on = (st.temp_x10 > (st.limit_c * 10));
        Update_LCD_Temperature();
        // One item per line, reusing the board->app messages of the spec
        BT_SendLine(st.lamp_on ? "ACK:LAMP:1" : "ACK:LAMP:0");
        BT_SendLine(st.plug_on ? "ACK:PLUG:1" : "ACK:PLUG:0");
        Send_Door();
        Send_Temp();
        Send_Alarm();
        return;
    }
}

static void LCD_ShowHeader(void)
{
    LCD_SetCursor(0U, 0U);
    LCD_WriteString("Room Temperature");
}



/* --------------------------------- public API ---------------------------- */
void App_Init(void) {
    Time_Init();
    initialize_BT();
    Relay_Init();
    Door_Init();
    LM35_Init();


    st.lamp_on  = false;
    st.plug_on  = false;
    st.limit_c  = DEFAULT_LIMIT_C;
    st.temp_x10 = LM35_ReadTenthsC();

    if (LCD_Init()) {
        LCD_ShowHeader();
        Update_LCD_Temperature();
    }

    st.alarm_on = false;                 // first 1 s tick reports ALARM:1 if needed

    next_temp_ms = Time_Millis() + TEMP_PERIOD_MS;
}

void App_Task(void) {
    static char line[LINE_MAX_LEN];

    // Door: one message per debounced change
    if (Door_Update()) {
        Send_Door();
    }

    // Temperature: every 1 s send TEMP, then ALARM if it changed
    if ((int32_t)(Time_Millis() - next_temp_ms) >= 0) {
        next_temp_ms += TEMP_PERIOD_MS;
        st.temp_x10 = LM35_ReadTenthsC();

        Send_Temp();
        Evaluate_Alarm();
        if (!LCD_IsReady() && LCD_Init()) {
            LCD_ShowHeader();          /* LCD came up late, or recovered after an I2C glitch */
        }
        Update_LCD_Temperature();  // once, after the reading
    }

    // Commands from the phone
    if (BT_ReadLine(line, sizeof(line))) {
        Process_Line(line);
    }
}
