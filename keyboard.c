#include "ch552_regs.h"
#include "config.h"

#define DEBOUNCE_MS 8
#define QUEUE_SIZE 8
#define KEYS_MASK 0x70
#define PICK_TIMEOUT_MS 12000
#define PICK_REPORT_ID 0x22
#define PICK_CONTROL_ID 0x23
#define INFO_ID 0x24
#define FW_MAJOR 1
#define FW_MINOR 3

/* PCB bottom-side U1: left=P1.6, middle=P1.5, right=P1.4. */
enum {LOGO=4, RECORD=2, AI=1};
enum {CONTROL_NONE, RECEIVE_LEDS, RECEIVE_MAP, RECEIVE_CHORD, RECEIVE_PICK, APPLY_ADDRESS};
enum {REPORT_NONE, REPORT_PRESS, REPORT_RELEASE, REPORT_REFRESH};

static DMA_AT(0) uint8_t ep0[64];
static DMA_AT(64) uint8_t ep1[64];
static DMA_AT(128) uint8_t ep2[64];

#include "keymap.h"

static uint8_t configuration, idle_rate, led_bits, pending_address;
static uint8_t next_idle_rate, pick_length;
static uint8_t control_action, halted, report_kind, current_usage, current_modifiers, map_halted;
static uint16_t idle_elapsed;
static uint8_t queue[QUEUE_SIZE], read_pos, write_pos, queue_count;
static uint8_t candidate, stable_count, armed;
static uint8_t pick_mask, pick_dirty, pick_wait_release;
static uint16_t pick_remaining;

static FLASH uint8_t device_desc[] = {
    18,1,0,2,0,0,0,64, USB_VID & 255, USB_VID >> 8, USB_PID & 255, USB_PID >> 8,
    3,2,1,2,0,1
};
static FLASH uint8_t report_desc[] = {
    0x05,1, 0x09,6, 0xa1,1,             /* keyboard collection */
    0x05,7, 0x19,0xe0, 0x29,0xe7, 0x15,0, 0x25,1,
    0x75,1, 0x95,8, 0x81,2,              /* modifier byte */
    0x95,1, 0x75,8, 0x81,1,              /* reserved byte */
    0x95,5, 0x75,1, 0x05,8, 0x19,1, 0x29,5, 0x91,2,
    0x95,1, 0x75,3, 0x91,1,              /* keyboard LEDs, one output byte */
    0x95,6, 0x75,8, 0x15,0, 0x25,KEYBOARD_USAGE_MAX,
    0x05,7, 0x19,0, 0x29,KEYBOARD_USAGE_MAX, 0x81,0, 0xc0
};
/* The configuration collection has its own interface, separate from the
   keyboard collection that browsers protect from WebHID access. */
static FLASH uint8_t map_desc[] = {
    0x06,0x43,0xff, 0x09,1, 0xa1,1,
    0x15,0, 0x26,0xff,0, 0x75,8,
    0x85,FEATURE_ID, 0x09,2, 0x95,FEATURE_LENGTH-1, 0xb1,2,
    0x85,PICK_REPORT_ID, 0x09,3, 0x95,1, 0x81,2,
    0x85,PICK_CONTROL_ID, 0x09,4, 0x95,1, 0xb1,2,
    0x85,CHORD_ID, 0x09,6, 0x95,CHORD_LENGTH-1, 0xb1,2,
    0x85,INFO_ID, 0x09,5, 0x95,4, 0xb1,2,
    0xc0
};
static FLASH uint8_t config_desc[] = {
    9,2,59,0,2,1,0,0x80,50,              /* bus powered; requests up to 100 mA */
    9,4,0,0,1,3,0,0,0,                   /* HID keyboard, report descriptor protocol */
    9,0x21,0x11,1,0,1,0x22,sizeof(report_desc),0,
    7,5,0x81,3,8,0,4,                    /* EP1 interrupt IN, 4 ms */
    9,4,1,0,1,3,0,0,0,
    9,0x21,0x11,1,0,1,0x22,sizeof(map_desc),0,
    7,5,0x82,3,8,0,4                     /* Physical-key reports in select mode. */
};
static FLASH uint8_t lang_desc[]={4,3,9,4};
static FLASH uint8_t maker_desc[]={22,3,'C',0,'y',0,'b',0,'e',0,'r',0,'B',0,'r',0,'a',0,'i',0,'n',0};
static FLASH uint8_t name_desc[]={28,3,'C',0,'y',0,'b',0,'e',0,'r',0,'B',0,'r',0,'a',0,'i',0,'n',0,' ',0,'3',0,'K',0};

/* Single-packet EP0 implementation: a descriptor must be shorter than 64
   so the USB data stage ends in a short packet, including oversized requests. */
#define CHECK_DESCRIPTOR(name) typedef char name##_fits_ep0[(sizeof(name) < sizeof(ep0)) ? 1 : -1]
CHECK_DESCRIPTOR(device_desc);
CHECK_DESCRIPTOR(config_desc);
CHECK_DESCRIPTOR(report_desc);
CHECK_DESCRIPTOR(map_desc);
CHECK_DESCRIPTOR(lang_desc);
CHECK_DESCRIPTOR(maker_desc);
CHECK_DESCRIPTOR(name_desc);

static void clear_actions(void) {
    read_pos = write_pos = queue_count = 0;
    report_kind = REPORT_NONE;
    current_usage = current_modifiers = 0;
    candidate = 0xff;
    stable_count = armed = 0;
    idle_elapsed = 0;
}
static void reset_interface(void) {
    UEP1_CTRL = AUTO_TOGGLE | RX_NAK | TX_NAK;
    UEP1_T_LEN = 0;
    halted = 0;
    clear_actions();
}
/* EP1 may already contain an in-flight key-down. Cancel any pending data,
   then send a release so the host never leaves a modifier held. */
static void set_pick_mode(uint8_t enabled) {
    UEP1_CTRL=(UEP1_CTRL & ~3) | (halted ? TX_STALL : TX_NAK);
    clear_actions(); report_kind=REPORT_RELEASE;
    pick_remaining=enabled ? PICK_TIMEOUT_MS : 0;
    pick_mask=pick_dirty=0;
    pick_wait_release=enabled;
}
static void reset_map_interface(void) {
    UEP2_CTRL = AUTO_TOGGLE | RX_NAK | TX_NAK;
    UEP2_T_LEN = map_halted = 0;
    if (pick_remaining) set_pick_mode(0);
}
static void bus_reset(void) {
    USB_DEV_AD = configuration = idle_rate = next_idle_rate = led_bits = 0;
    control_action = CONTROL_NONE;
    UEP0_CTRL = RX_ACK | TX_NAK;
    UEP0_T_LEN = 0;
    reset_interface();
    reset_map_interface();
}
static void control_reply(uint8_t length) {
    UEP0_T_LEN = length;
    UEP0_CTRL = RX_DATA1 | TX_DATA1 | RX_ACK | TX_ACK;
}
static void stall(void) {
    control_action = CONTROL_NONE;
    UEP0_T_LEN = 0;
    UEP0_CTRL = RX_STALL | TX_STALL;
}
static uint16_t little_endian(uint8_t offset) {
    return ep0[offset] | ((uint16_t)ep0[offset+1] << 8);
}
static void setup_packet(void) {
    uint8_t type = ep0[0], req = ep0[1], len = 0, i;
    uint16_t value = little_endian(2), index = little_endian(4), asked = little_endian(6);
    FLASH uint8_t *descriptor = 0;
    control_action = CONTROL_NONE;
    if (USB_RX_LEN != 8) { stall(); return; }
    if (req == 6 && (type == 0x80 || type == 0x81)) {
        if (type == 0x80) {
            switch (value) {
            case 0x0100: descriptor=device_desc; len=sizeof(device_desc); break;
            case 0x0200: descriptor=config_desc; len=sizeof(config_desc); break;
            case 0x0300: descriptor=lang_desc; len=sizeof(lang_desc); break;
            case 0x0301: descriptor=maker_desc; len=sizeof(maker_desc); break;
            case 0x0302: descriptor=name_desc; len=sizeof(name_desc); break;
            }
        } else if (!index && value == 0x2200) {
            descriptor=report_desc; len=sizeof(report_desc);
        } else if (!index && value == 0x2100) {
            descriptor=config_desc+18; len=9;
        }
        else if (index==1 && value==0x2200) { descriptor=map_desc; len=sizeof(map_desc); }
        else if (index==1 && value==0x2100) { descriptor=config_desc+43; len=9; }
        if (!descriptor) { stall(); return; }
        if (len > asked) len=asked;
        for (i=0; i<len; ++i) ep0[i]=descriptor[i];
    } else if (type==0 && req==5 && !asked && !index && value<128) {
        pending_address=value;
        control_action=APPLY_ADDRESS;
    } else if (type==0 && req==9 && !asked && !index && value<2) {
        configuration=value;
        reset_interface();
        reset_map_interface();
    } else if (type==0x80 && req==8 && !index && !value) {
        ep0[0]=configuration; len=1;
    } else if (req==0 && (type==0x80 || type==0x81 || type==0x82) &&
               !value &&
               ((!index) || (type==0x81 && index==1) ||
                (type==0x82 && (index==0x80 || index==0x81 || index==0x82)))) {
        if (!configuration && (type==0x81 || index==0x81 || index==0x82)) { stall(); return; }
        ep0[0]=(type==0x82 && index==0x81) ? halted : ((type==0x82 && index==0x82) ? map_halted : 0);
        ep0[1]=0; len=2;
    } else if (!configuration) {
        stall(); return;
    } else if (type==2 && (req==1 || req==3) && index==0x81 && !asked && !value) {
        if (req==1) {
            reset_interface(); /* reset DATA toggle as required for CLEAR_FEATURE */
            report_kind=REPORT_RELEASE; /* discard stale keys and clear the host */
        } else {
            halted=1;
            UEP1_CTRL=AUTO_TOGGLE | RX_NAK | TX_STALL;
        }
    } else if (type==2 && (req==1 || req==3) && index==0x82 && !asked && !value) {
        if (req==1) reset_map_interface();
        else { map_halted=1; UEP2_CTRL=AUTO_TOGGLE | RX_NAK | TX_STALL; }
    } else if (type==0x81 && req==10 && index<=1 && !value) {
        ep0[0]=0; len=1;
    } else if (type==1 && req==11 && !index && !value && !asked) {
        reset_interface(); report_kind=REPORT_RELEASE;
    } else if (type==1 && req==11 && index==1 && !value && !asked) {
        reset_map_interface();
    } else if (type==0xa1 && index==1 && req==1 && value==(0x0300 | INFO_ID)) {
        /* Read-only identity. */
        ep0[0]=INFO_ID; ep0[1]='3'; ep0[2]='K';
        ep0[3]=FW_MAJOR; ep0[4]=FW_MINOR; len=5;
    } else if (type==0xa1 && index==1 && req==1 && value==(0x0300 | CHORD_ID)) {
        ep0[0]=CHORD_ID; ep0[1]=CHORD_VERSION; ep0[2]=revision;
        for (i=0;i<EXT_BYTES;++i) ep0[3+i]=keymap[i];
        len=CHORD_LENGTH;
    } else if (type==0xa1 && index==1 && req==1 && value==(0x0300 | FEATURE_ID) && !has_chords()) {
        ep0[0]=FEATURE_ID; ep0[1]=FEATURE_VERSION; ep0[2]=revision;
        for (i=0;i<MAP_BYTES;++i) ep0[3+i]=keymap[i];
        len=FEATURE_LENGTH;
    } else if (type==0x21 && index==1 && req==9 && (
               (value==(0x0300 | FEATURE_ID) && asked==FEATURE_LENGTH && !has_chords()) ||
               (value==(0x0300 | CHORD_ID) && asked==CHORD_LENGTH))) {
        control_action=asked==CHORD_LENGTH ? RECEIVE_CHORD : RECEIVE_MAP;
        UEP0_T_LEN=0; UEP0_CTRL=RX_DATA1 | TX_DATA1 | RX_ACK | TX_NAK;
        return;
    } else if (type==0xa1 && index==1 && req==1 && value==(0x0300 | PICK_CONTROL_ID)) {
        ep0[0]=PICK_CONTROL_ID; ep0[1]=pick_remaining ? 1 : 0; len=2;
    } else if (type==0x21 && index==1 && req==9 && value==(0x0300 | PICK_CONTROL_ID) &&
               (asked==2 || asked==CHORD_LENGTH || asked==FEATURE_LENGTH)) {
        pick_length=(uint8_t)asked;
        control_action=RECEIVE_PICK;
        UEP0_T_LEN=0; UEP0_CTRL=RX_DATA1 | TX_DATA1 | RX_ACK | TX_NAK;
        return;
    } else if (type==0x21 && !index && req==10 && !asked && !(value & 255)) {
        next_idle_rate=value>>8;
        /* HID 1.11 7.2.4 anchors the new period at the last input report.
           A request in the last <4 ms of the old period applies after its report. */
        if (!idle_rate || idle_elapsed+4 <= (uint16_t)idle_rate*4)
            idle_rate=next_idle_rate;
    } else if (type==0xa1 && !index && req==2 && !value) {
        ep0[0]=idle_rate; len=1;
    } else if (type==0x21 && !index && req==9 && value==0x0200 && asked==1) {
        control_action=RECEIVE_LEDS;
        UEP0_T_LEN=0; UEP0_CTRL=RX_DATA1 | TX_DATA1 | RX_ACK | TX_NAK;
        return;
    } else if (type==0xa1 && !index && req==1 && value==0x0100) {
        for (i=0;i<8;++i) ep0[i]=0;
        ep0[0]=current_modifiers; ep0[2]=current_usage; len=8;
        if (current_usage) for (i=0;i<5;++i) ep0[3+i]=current_extra[i];
    } else if (type==0xa1 && !index && req==1 && value==0x0200) {
        ep0[0]=led_bits; len=1;
    } else {
        stall(); return;
    }
    if (len>asked) len=asked;
    control_reply(len);
}
static void scan(uint8_t down) {
    if (!configuration) return;
    if (down!=candidate) { candidate=down; stable_count=0; }
    if (stable_count==DEBOUNCE_MS) return;
    if (++stable_count<DEBOUNCE_MS) return;
    if (pick_remaining) {
        if (pick_wait_release) {
            if (!down) pick_wait_release=0;
        } else if (down!=pick_mask) {
            pick_mask=down;
            pick_dirty=1;
        }
        return;
    }
    if (!down) { armed=1; return; }
    if (armed && (down==LOGO || down==RECORD || down==AI) && queue_count<QUEUE_SIZE) {
        queue[write_pos]=down;
        write_pos=(write_pos+1)%QUEUE_SIZE; ++queue_count;
    }
    armed=0; /* one action until all switches have settled open */
}
static void sample_inputs(uint8_t down) {
    if (pick_remaining && !--pick_remaining) set_pick_mode(0);
    scan(down);
    /* Keep the age even when idle reports are disabled. A new shorter period
       may already have expired as soon as the host enables periodic reports. */
    if (idle_elapsed<1020) ++idle_elapsed;
}
static void offer_report(void) {
    uint8_t action, i;
    if (!configuration || halted || (UEP1_CTRL & 3)!=TX_NAK) return;
    if (report_kind==REPORT_RELEASE) {
        current_usage=current_modifiers=0;
    } else if (queue_count) {
        action=queue[read_pos];
        read_pos=(read_pos+1)%QUEUE_SIZE; --queue_count;
        i=action==LOGO ? 0 : (action==RECORD ? 2 : 4);
        current_modifiers=keymap[i]; current_usage=keymap[i+1];
        action=MAP_BYTES+5*(i>>1);
        for (i=0;i<5;++i) current_extra[i]=keymap[action+i];
        report_kind=REPORT_PRESS;
    } else if (idle_rate && idle_elapsed >= (uint16_t)idle_rate*4) {
        report_kind=REPORT_REFRESH;
    } else return;
    for (i=0;i<8;++i) ep1[i]=0;
    ep1[0]=current_modifiers; ep1[2]=current_usage;
    if (current_usage) for (i=0;i<5;++i) ep1[3+i]=current_extra[i];
    UEP1_T_LEN=8; UEP1_CTRL &= ~3;
}
static void offer_pick_report(void) {
    if (!configuration || map_halted || !pick_dirty || (UEP2_CTRL & 3)!=TX_NAK) return;
    ep2[0]=PICK_REPORT_ID; ep2[1]=pick_mask;
    pick_dirty=0;
    UEP2_T_LEN=2; UEP2_CTRL &= ~3;
}
static void transfer(void) {
    switch (USB_INT_ST & 0x3f) {
    case 0x30: setup_packet(); break;
    case 0x20: /* EP0 IN ACK. All descriptors fit a single EP0 packet. */
        if (control_action==APPLY_ADDRESS) USB_DEV_AD=pending_address;
        control_action=CONTROL_NONE;
        UEP0_CTRL=RX_DATA1 | RX_ACK | TX_NAK; UEP0_T_LEN=0;
        break;
    case 0x00:
        if (!(USB_INT_ST & 0x40)) break; /* duplicate DATA packet */
        if (control_action==RECEIVE_LEDS) {
            if (USB_RX_LEN!=1) { stall(); break; }
            led_bits=ep0[0];
            control_action=CONTROL_NONE;
            UEP0_T_LEN=0;
            /* EP0 toggles manually. A repeated DATA1 OUT must leave the
               DATA1 zero-length status IN armed if its OUT ACK was lost. */
            UEP0_CTRL=TX_DATA1 | RX_ACK | TX_ACK;
        } else if (control_action==RECEIVE_MAP || control_action==RECEIVE_CHORD) {
            if (!save_map(control_action==RECEIVE_CHORD)) { stall(); break; }
            control_action=CONTROL_NONE; UEP0_T_LEN=0;
            UEP0_CTRL=TX_DATA1 | RX_ACK | TX_ACK;
        } else if (control_action==RECEIVE_PICK) {
            if (USB_RX_LEN!=pick_length || ep0[0]!=PICK_CONTROL_ID || ep0[1]>1) { stall(); break; }
            while (pick_length>2) {
                if (ep0[--pick_length]) { stall(); return; }
            }
            /* Cancel a pending physical report before arming a new session.
               Preserve TX toggle until the host next acknowledges a packet. */
            UEP2_CTRL=(UEP2_CTRL & ~3) | (map_halted ? TX_STALL : TX_NAK);
            set_pick_mode(ep0[1]);
            control_action=CONTROL_NONE; UEP0_T_LEN=0;
            UEP0_CTRL=TX_DATA1 | RX_ACK | TX_ACK;
        } else {
            UEP0_CTRL=RX_ACK | TX_NAK;
        }
        break;
    case 0x21:
        UEP1_CTRL=(UEP1_CTRL & ~3) | TX_NAK;
        report_kind=report_kind==REPORT_PRESS ? REPORT_RELEASE : REPORT_NONE;
        idle_elapsed=0;
        idle_rate=next_idle_rate;
        break;
    case 0x22:
        UEP2_CTRL=(UEP2_CTRL & ~3) | TX_NAK;
        break;
    }
}
#ifndef HOST_TEST
static void init_hardware(void) {
    /* Internal 24 MHz source / PLL. 16 MHz CPU needs VCC >3.3 V (R3.1 uses VBUS).
       Timer 2 sees Fsys/4 = 4 MHz: 4000 ticks = 1 ms. */
    SAFE_MOD=0x55; SAFE_MOD=0xaa; CLOCK_CFG=(CLOCK_CFG & ~7) | 5;
    SAFE_MOD=0;
    P1 |= KEYS_MASK; P1_MOD_OC |= KEYS_MASK; P1_DIR_PU |= KEYS_MASK;
    T2CON=0; T2MOD=0x40;
    RCAP2H=TH2=0xf0; RCAP2L=TL2=0x60; T2CON=4;
    USB_CTRL=0; USB_INT_EN=USB_TRANSFER | USB_RESET | USB_SUSPEND;
    UEP0_DMA_H=UEP0_DMA_L=UEP1_DMA_H=0; UEP1_DMA_L=64;
    UEP2_DMA_H=0; UEP2_DMA_L=128;
    UEP2_3_MOD=0x04;
    UEP4_1_MOD=0x40; /* TX-only buffer begins at UEP1_DMA */
    load_map();
    bus_reset();
    USB_INT_FG=0x1f;
    USB_CTRL=0x29; /* internal D+ pull-up, busy/NAK gating, DMA */
    UDEV_CTRL=0x81; /* disable DP/DM pulldowns; enable full-speed port */
}
void main(void) {
    init_hardware();
    for (;;) {
        uint8_t flags=USB_INT_FG;
        if (flags & USB_RESET) {
            bus_reset(); USB_INT_FG=USB_RESET | USB_TRANSFER; continue;
        }
        if (flags & USB_TRANSFER) { transfer(); USB_INT_FG=USB_TRANSFER; }
        if (flags & USB_SUSPEND) {
            USB_INT_FG=USB_SUSPEND;
            if (USB_MIS_ST & 4) {
                if (pick_remaining) set_pick_mode(0);
                UEP1_CTRL=(UEP1_CTRL & ~3) | (halted ? TX_STALL : TX_NAK);
                clear_actions(); report_kind=REPORT_RELEASE;
                SAFE_MOD=0x55; SAFE_MOD=0xaa; WAKE_CTRL=0x80; SAFE_MOD=0;
                if (USB_MIS_ST & 4) PCON |= 2;
                SAFE_MOD=0x55; SAFE_MOD=0xaa; WAKE_CTRL=0; SAFE_MOD=0;
            }
        }
        if (T2CON & 0x80) {
            T2CON &= ~0x80;
            sample_inputs((~P1 & KEYS_MASK)>>4);
        }
        offer_report();
        offer_pick_report();
    }
}
#endif
