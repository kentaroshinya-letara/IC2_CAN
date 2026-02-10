#include <xc.h>
#include <stdint.h>

//====================================================
// PLL?????8MHz???????? FCY = FOSC/2 = 4MHz
// ?Timer????
//====================================================
#define FCY 4000000UL

// LED: RE7 (pin39) High=ON
#define LED_ON()   (LATEbits.LATE7 = 1)
#define LED_OFF()  (LATEbits.LATE7 = 0)


// GPIO: RE6 (pin37)  High/Low
#define RE6_HI()   (LATEbits.LATE6 = 1)
#define RE6_LO()   (LATEbits.LATE6 = 0)


static volatile uint16_t g_msTick  = 0;   // 1ms tick ????
static volatile uint8_t  g_nodeId  = 1;
static volatile uint16_t g_step_ms = 1;   // ???????ms
static volatile uint8_t  g_step_idx = 0;  // ???????????

typedef struct {
    uint8_t  led_on;  // 1=ON, 0=OFF
    uint16_t ms;      // ????(ms)
} step_t;

// --- NodeID???????????????????250ms???---
// Node1: ON250 OFF1750
static const step_t pattern1[] = {
    {1, 500}, {0, 500}, {0, 1500}
};

// Node2: ON250 OFF250 ON250 OFF250 OFF1000
static const step_t pattern2[] = {
    {1, 500}, {0, 500}, {1, 500}, {0, 500}, {0, 500}
};

// Node3: (ON250 OFF250)x3 + OFF500
static const step_t pattern3[] = {
    {1, 250}, {0, 250}, {1, 250}, {0, 250}, {1, 250}, {0, 250}, {0, 1000}
};

// Node4: ON250 OFF250?2??4????
static const step_t pattern4[] = {
    {1, 250}, {0, 250}, {1, 250}, {0, 250}, {1, 250}, {0, 250}, {1, 250}, {0, 250}, {0, 500}

};

static const step_t* g_pat = pattern1;
static uint8_t g_pat_len  = 2;

static uint8_t read_node_id(void)
{
    // RE10=bit0, RE11=bit1
    uint8_t b0 = PORTEbits.RE10;
    uint8_t b1 = PORTEbits.RE11;
    return (uint8_t)(((b1 << 1) | b0) + 1); // 1..4
}

static void apply_pattern_for_node(uint8_t nodeId)
{
    switch (nodeId) {
        case 1: g_pat = pattern1; g_pat_len = (uint8_t)(sizeof(pattern1)/sizeof(pattern1[0])); break;
        case 2: g_pat = pattern2; g_pat_len = (uint8_t)(sizeof(pattern2)/sizeof(pattern2[0])); break;
        case 3: g_pat = pattern3; g_pat_len = (uint8_t)(sizeof(pattern3)/sizeof(pattern3[0])); break;
        case 4: g_pat = pattern4; g_pat_len = (uint8_t)(sizeof(pattern4)/sizeof(pattern4[0])); break;
        default:g_pat = pattern1; g_pat_len = (uint8_t)(sizeof(pattern1)/sizeof(pattern1[0])); break;
    }

    g_step_idx = 0;
    g_step_ms  = g_pat[0].ms;
    if (g_pat[0].led_on) LED_ON(); else LED_OFF();
}

static void io_init(void)
{
    // dsPIC33?????????????????????????I/O????????[1](https://github.com/microchip-pic-avr-examples/dspic33-dsc-bootloader-code-examples)

    // ---- RE10/RE11: ?? ----
    TRISEbits.TRISE10 = 1;
    TRISEbits.TRISE11 = 1;

    // ---- RE7: ???LED?----
    TRISEbits.TRISE7  = 0;

    // ---- RE6: LED2----
    TRISEbits.TRISE6  = 0;
    
    
    LED_OFF();
    RE6_LO();   // ?????????Lo?????
}

static void timer1_init_1ms(void)
{
    // Timer1? 1ms ?????
    // PR1 = (FCY / prescaler / 1000) - 1
    // prescaler 1:1 ??? PR1 = (FCY/1000)-1 = 3999 (FCY=4MHz?)
    T1CON = 0;
    TMR1  = 0;

    T1CONbits.TCKPS = 0; // 1:1
    PR1 = (uint16_t)((FCY / 1000UL) - 1UL);

    IFS0bits.T1IF = 0;
    IEC0bits.T1IE = 1;
    IPC0bits.T1IP = 4;  // ??????

    T1CONbits.TON = 1;
}

void __attribute__((interrupt, no_auto_psv)) _T1Interrupt(void)
{
    IFS0bits.T1IF = 0;

    g_msTick++; // 1ms tick

    // LED?????????
    if (g_step_ms > 0) {
        g_step_ms--;
        return;
    }

    // ??????
    g_step_idx++;
    if (g_step_idx >= g_pat_len) g_step_idx = 0;

    g_step_ms = g_pat[g_step_idx].ms;
    if (g_pat[g_step_idx].led_on) LED_ON(); else LED_OFF();
}

int main(void)
{
    io_init();
    timer1_init_1ms();

    // ???10ms?????????????
    uint16_t t0 = g_msTick;
    while ((uint16_t)(g_msTick - t0) < 10) { /* wait */ }

    g_nodeId = read_node_id();
    apply_pattern_for_node(g_nodeId);

    // 100ms???NodeID?????????????????????
    uint16_t lastRead = g_msTick;

    
    // ????RE6???
    uint16_t bootTick = g_msTick;   // ????????5??????
    uint16_t re6Tick  = 0;
    uint8_t  re6State = 0;          // 0:??(5???) 1:Hi?(3?) 2:??(Lo??)

    
    
    while (1) {
        
        
        //================================================
        // ???????5???RE6?3?Hi???Lo??
        //================================================
        if (re6State == 0) {
            if ((uint16_t)(g_msTick - bootTick) >= 5000) {
                RE6_HI();
                re6Tick  = g_msTick;
                re6State = 1;
            }
        } else if (re6State == 1) {
            if ((uint16_t)(g_msTick - re6Tick) >= 3000) {
                RE6_LO();
                re6State = 2; // ???????Lo???
            }
        }

        
        
        //================================================
        // ???NodeID???100ms???
        //================================================

        if ((uint16_t)(g_msTick - lastRead) >= 100) {
            lastRead = g_msTick;
            uint8_t nid = read_node_id();
            if (nid != g_nodeId) {
                g_nodeId = nid;
                apply_pattern_for_node(g_nodeId);
            }
        }
    }
}