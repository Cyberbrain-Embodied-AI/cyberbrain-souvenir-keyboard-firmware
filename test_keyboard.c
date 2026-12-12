/* Host-side functional checks run against the exact code linked for CH552.
 * SFR reads/writes are ordinary variables. USB timing and ADC rails are physical tests. */
#define HOST_TEST
#include "keyboard.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void setup(uint8_t type,uint8_t req,uint16_t value,uint16_t index,uint16_t len) {
    uint8_t payload[]={type,req,value,value>>8,index,index>>8,len,len>>8};
    memcpy(ep0,payload,8);
    USB_INT_ST=0x30; USB_RX_LEN=8;
    transfer();
}
static void ack_in(void) { USB_INT_ST=0x21; transfer(); }
static void tick(uint8_t mask, unsigned n) {while(n--) sample_inputs(mask);}
static void boot(uint8_t startup_mask) {
    bus_reset();
    tick(startup_mask,24);
    setup(0,9,1,0,0); assert(configuration==1);
    tick(startup_mask,8); tick(0,8);
}
static void expect_chord(uint8_t key,uint8_t mod,uint8_t usage) {
    uint8_t pressed[8]={mod,0,usage,0,0,0,0,0}, released[8]={0};
    tick(key,8); offer_report();
    assert(UEP1_T_LEN==8 && (UEP1_CTRL&3)==TX_ACK && !memcmp(pressed,ep1,8));
    offer_report(); assert(!memcmp(pressed,ep1,8)); /* until host ACK */
    ack_in(); offer_report(); assert(!memcmp(released,ep1,8)); ack_in();
    tick(key,100); offer_report(); assert((UEP1_CTRL&3)==TX_NAK);
    tick(0,8);
}
static void expect_idle_change(void) {
    bus_reset();
    setup(0,5,7,0,0); USB_INT_ST=0x20; transfer();
    setup(0x81,0,0,0,2); assert((UEP0_CTRL&3)==TX_STALL);
    setup(0x82,0,0,0x81,2); assert((UEP0_CTRL&3)==TX_STALL);
    setup(0x80,0,0,0,2); assert((UEP0_CTRL&3)==TX_ACK && UEP0_T_LEN==2);
    setup(0x82,0,0,0x80,2); assert((UEP0_CTRL&3)==TX_ACK && UEP0_T_LEN==2);
    setup(0,9,1,0,0);
    setup(0x81,0,0,0,2); assert((UEP0_CTRL&3)==TX_ACK && UEP0_T_LEN==2);
    setup(0x82,0,0,0x81,2); assert((UEP0_CTRL&3)==TX_ACK && UEP0_T_LEN==2);

    /* 60 ms after the last report, switch from 100 ms to 20 ms. */
    setup(0x21,10,0x1900,0,0);
    tick(0,100); offer_report(); assert((UEP1_CTRL&3)==TX_ACK); ack_in();
    tick(0,60); setup(0x21,10,0x0500,0,0);
    offer_report(); assert((UEP1_CTRL&3)==TX_ACK); ack_in();
    /* Keep the imminent report when 3 ms remain, then use the new 40 ms rate. */
    tick(0,17); setup(0x21,10,0x0a00,0,0);
    tick(0,2); offer_report(); assert((UEP1_CTRL&3)==TX_NAK);
    tick(0,1); offer_report(); assert((UEP1_CTRL&3)==TX_ACK); ack_in();
    tick(0,39); offer_report(); assert((UEP1_CTRL&3)==TX_NAK);
    tick(0,1); offer_report(); assert((UEP1_CTRL&3)==TX_ACK); ack_in();
    /* At 4 ms before expiry, a longer period takes effect immediately. */
    tick(0,36); setup(0x21,10,0x1900,0,0);
    tick(0,4); offer_report(); assert((UEP1_CTRL&3)==TX_NAK);
    tick(0,60); offer_report(); assert((UEP1_CTRL&3)==TX_ACK); ack_in();
    /* A period of zero inhibits duplicates while the age still advances. */
    setup(0x21,10,0,0,0); tick(0,1100);
    offer_report(); assert((UEP1_CTRL&3)==TX_NAK);
    setup(0x21,10,0xff00,0,0); offer_report(); assert((UEP1_CTRL&3)==TX_ACK);
}
static void expect_mapping(uint8_t mod, uint8_t usage) {
    setup(0xa1,1,0x0321,1,9);
    assert(UEP0_T_LEN==9 && ep0[0]==FEATURE_ID && ep0[1]==FEATURE_VERSION);
    assert(ep0[3]==mod && ep0[4]==usage);
}
static uint8_t change_mapping(uint8_t mod, uint8_t usage, uint8_t rev, uint8_t length) {
    uint8_t buffer[]={FEATURE_ID,FEATURE_VERSION,rev,mod,usage,0,RECORD_USAGE,0,AI_USAGE};
    setup(0x21,9,0x0321,1,9);
    memcpy(ep0,buffer,sizeof(buffer));
    USB_RX_LEN=length; USB_INT_ST=0x40; transfer();
    return UEP0_CTRL & 3;
}
static void expect_storage(void) {
    uint8_t backup[128];
    memset(mock_flash,255,sizeof(mock_flash)); load_map(); boot(0);
    assert(active_slot==0xff && revision==0);
    expect_mapping(0,LOGO_USAGE);
    setup(0x81,6,0x2100,1,255);
    assert(UEP0_T_LEN==9 && ep0[7]==sizeof(map_desc));
    setup(0x81,6,0x2200,1,255);
    assert(UEP0_T_LEN==sizeof(map_desc) && !memcmp(ep0,map_desc,sizeof(map_desc)));
    setup(0xa1,1,0x0324,1,5);
    assert(UEP0_T_LEN==5 && ep0[0]==0x24 && ep0[1]=='3' && ep0[2]=='K' && ep0[3]==1 && ep0[4]==3);
    setup(0xa1,1,0x0324,1,2); assert(UEP0_T_LEN==2);
    setup(0x21,9,0x0324,1,5); assert((UEP0_CTRL&3)==TX_STALL);
    setup(0xa1,1,0x0324,0,5); assert((UEP0_CTRL&3)==TX_STALL);
    setup(0xa1,1,0x0321,0,9);
    assert((UEP0_CTRL&3)==TX_STALL);
    assert(change_mapping(1,6,0,8)==TX_STALL);
    assert(change_mapping(1,0xe0,0,9)==TX_STALL);
    assert(change_mapping(1,6,0,9)==TX_ACK && revision==1);
    expect_mapping(1,6);
    expect_chord(LOGO,1,6); /* Ctrl+C then all-zero release */
    assert(change_mapping(0,0x29,0,9)==TX_STALL); /* stale editor */
    assert(change_mapping(1,6,1,9)==TX_ACK && revision==1);
    memcpy(backup,mock_flash,sizeof(backup));
    for (int budget=0;budget<25;++budget) {
        mock_write_budget=budget;
        assert(change_mapping(8,6,1,9)==TX_STALL);
        boot(0); load_map();
        assert(revision==1); expect_mapping(1,6);
        memcpy(mock_flash,backup,sizeof(backup));
    }
    mock_write_budget=-1;
    assert(change_mapping(8,6,1,9)==TX_ACK);
    boot(0); load_map();
    assert(revision==2); expect_mapping(8,6); expect_chord(LOGO,8,6);
    for (int n=0;n<270;++n) {
        uint8_t expected=revision+1, next=(n&1)? 5 : 6;
        assert(change_mapping(2,next,revision,9)==TX_ACK);
        boot(0); load_map();
        assert(revision==expected); expect_mapping(2,next);
    }
    mock_flash[active_slot*RECORD_BYTES+23]^=1;
    boot(0); load_map();
    assert(revision==(uint8_t)(272-1)); expect_mapping(2,6);
}
static uint8_t write_chord(uint8_t *report,uint8_t size) {
    setup(0x21,9,0x0325,1,24);
    memcpy(ep0,report,24); USB_RX_LEN=size; USB_INT_ST=0x40; transfer();
    return UEP0_CTRL & 3;
}
static void expect_multi(void) {
    uint8_t msg[24]={0x25,2,255,1,4,0,105,0,106,22};
    uint8_t down[8]={1,0,4,22}, up[8]={0};
    uint8_t last[8]={11,0,4,5,6,7,8,9};
    uint8_t old[9]={0xa5,255,2,6,0,105,0,106,0x7b};
    for (int i=1;i<=7;i++) old[8]=crc_byte(old[8],old[i]);
    for (int slot=0;slot<12;slot++) {
        for (int n=0;n<=25;n++) {
            memset(mock_flash,255,128);
            memcpy(mock_flash+slot*9,old,9);
            boot(0); load_map(); assert(legacy_loaded && revision==255);
            expect_mapping(2,6); mock_write_budget=n;
            assert(write_chord(msg,24)==(n==25 ? TX_ACK : TX_STALL));
            boot(0); load_map();
            if (n<25) { assert(revision==255); expect_mapping(2,6); }
            else assert(!legacy_loaded && !revision && has_chords());
        }
    }
    mock_write_budget=-1;
    assert(write_chord(msg,24)==TX_STALL);
    msg[2]=0;
    setup(0xa1,1,0x0325,1,24);
    assert(UEP0_T_LEN==24 && !memcmp(ep0,msg,24));
    setup(0xa1,1,0x0321,1,9); assert((UEP0_CTRL&3)==TX_STALL);
    setup(0x21,9,0x0321,1,9); assert((UEP0_CTRL&3)==TX_STALL);
    tick(LOGO,8); offer_report(); assert(!memcmp(ep1,down,8));
    setup(0xa1,1,0x0100,0,8); assert(!memcmp(ep0,down,8));
    ack_in(); offer_report(); assert(!memcmp(ep1,up,8)); ack_in(); tick(0,8);
    assert(write_chord(msg,23)==TX_STALL);
    msg[0]=33; assert(write_chord(msg,24)==TX_STALL); msg[0]=37;
    msg[9]=4; assert(write_chord(msg,24)==TX_STALL);
    msg[9]=0; msg[10]=6; assert(write_chord(msg,24)==TX_STALL);
    msg[9]=6; assert(write_chord(msg,24)==TX_STALL);
    msg[9]=0xe0; assert(write_chord(msg,24)==TX_STALL);
    msg[9]=22; msg[10]=0; msg[14]=5; msg[7]=11; msg[8]=4;
    for (int i=0;i<5;i++) msg[19+i]=5+i;
    assert(write_chord(msg,24)==TX_ACK);
    boot(0); load_map(); assert(revision==1);
    tick(RECORD,8); offer_report(); assert(ep1[2]==105 && ep1[3]==5 && !ep1[4]);
    ack_in(); offer_report(); ack_in(); tick(0,8);
    tick(AI,8); offer_report(); assert(!memcmp(last,ep1,8));
    msg[2]=1; memset(msg+9,0,15);
    assert(write_chord(msg,24)==TX_ACK);
    setup(0xa1,1,0x0100,0,8); assert(!memcmp(last,ep0,8));
    ack_in(); offer_report(); assert(!memcmp(ep1,up,8)); ack_in();
    expect_mapping(1,4);
    setup(0x21,9,0x0323,1,24);
    memset(ep0,0,24); ep0[0]=0x23;ep0[1]=1;ep0[23]=8;
    USB_INT_ST=0x40;USB_RX_LEN=24;transfer();assert((UEP0_CTRL&3)==TX_STALL);
    setup(0x21,9,0x0323,1,24);
    memset(ep0,0,24); ep0[0]=0x23;ep0[1]=1;
    USB_INT_ST=0x40;USB_RX_LEN=24;transfer();assert((UEP0_CTRL&3)==TX_ACK && pick_remaining);
    puts("PASS: Ctrl+A+S, 6 keys, release, legacy migration at all slots and write boundaries, readback and rejected edits.");
}
static void pick_control(uint8_t enabled) {
    setup(0x21,9,0x0323,1,2);
    ep0[0]=PICK_CONTROL_ID; ep0[1]=enabled;
    USB_RX_LEN=2; USB_INT_ST=0x40; transfer();
    assert((UEP0_CTRL&3)==TX_ACK);
    USB_INT_ST=0x20; transfer();
}
static void expect_physical_report(uint8_t mask) {
    offer_pick_report();
    assert(UEP2_T_LEN==2 && (UEP2_CTRL&3)==TX_ACK);
    assert(ep2[0]==PICK_REPORT_ID && ep2[1]==mask);
    USB_INT_ST=0x22; transfer();
}
static void expect_pick(void) {
    boot(0);
    tick(LOGO,8); offer_report(); ack_in(); /* modifier can already be down */
    pick_control(1);
    offer_report(); assert(!ep1[0] && !ep1[2]); ack_in();
    assert(pick_remaining==PICK_TIMEOUT_MS);
    tick(LOGO,15); assert(!pick_dirty); /* wait for initial release */
    tick(0,8);
    tick(LOGO,7); assert(!pick_dirty);
    tick(LOGO,1); expect_physical_report(LOGO);
    tick(LOGO|AI,8); expect_physical_report(LOGO|AI);
    tick(0,8); expect_physical_report(0);
    tick(RECORD,8); expect_physical_report(RECORD);
    offer_report(); assert((UEP1_CTRL&3)==TX_NAK);
    pick_control(0);
    offer_report(); assert(!ep1[0] && !ep1[2]); ack_in();
    tick(RECORD,20); assert(!queue_count); /* held physical key does not escape selection */
    tick(0,8);
    expect_chord(AI,keymap[4],keymap[5]);
    pick_control(1);
    tick(0,PICK_TIMEOUT_MS);
    assert(!pick_remaining);
    offer_report(); ack_in();
    tick(0,8);
    expect_chord(LOGO,keymap[0],keymap[1]);
    pick_control(1);
    bus_reset(); assert(!pick_remaining);
}
int main(void) {
    memset(mock_flash,255,sizeof(mock_flash)); load_map();
    boot(0);
    expect_chord(LOGO,0,LOGO_USAGE); expect_chord(RECORD,0,RECORD_USAGE); expect_chord(AI,0,AI_USAGE);
    boot(RECORD); assert(!queue_count);
    boot(LOGO); assert(!queue_count);
    tick(LOGO,7); tick(0,8); assert(!queue_count);
    tick(LOGO|RECORD,8);tick(LOGO,8); assert(!queue_count); tick(0,8);
    tick(AI,8); tick(0,8); tick(LOGO,8); tick(0,8); assert(queue_count==2);
    offer_report(); assert(ep1[2]==AI_USAGE); ack_in(); offer_report(); ack_in();
    offer_report(); assert(ep1[2]==LOGO_USAGE); ack_in(); offer_report(); ack_in();
    for (int i=0;i<10;i++){tick(LOGO,8); tick(0,8);}
    assert(queue_count==QUEUE_SIZE);
    bus_reset(); assert(!configuration && !queue_count && !USB_DEV_AD && !halted);
    tick(LOGO,32); assert(!queue_count);
    setup(0x80,6,0x0100,0,8); assert(UEP0_T_LEN==8 && ep0[7]==64);
    setup(0x80,6,0x0100,0,64); assert(UEP0_T_LEN==18 && ep0[0]==18);
    setup(0x80,6,0x0200,0,255); assert(UEP0_T_LEN==59 && ep0[2]==59 && ep0[4]==2 && ep0[25]==sizeof(report_desc));
    assert(ep0[14]==3 && ep0[15]==0 && ep0[16]==0);
    setup(0x81,6,0x2100,0,255); assert(UEP0_T_LEN==9 && ep0[1]==0x21);
    setup(0x81,6,0x2200,0,255); assert(UEP0_T_LEN==sizeof(report_desc) && !memcmp(ep0,report_desc,sizeof(report_desc)));
    setup(0x80,6,0x0301,0x409,255); assert(ep0[0]==UEP0_T_LEN && ep0[1]==3);
    setup(0x80,6,0x0302,0x409,255); assert(ep0[0]==UEP0_T_LEN && ep0[1]==3);
    setup(0x80,6,0x0303,0x409,255); assert(UEP0_CTRL==(RX_STALL|TX_STALL));
    setup(0,5,37,0,0); assert(!USB_DEV_AD); USB_INT_ST=0x20; transfer(); assert(USB_DEV_AD==37);
    setup(0,9,1,0,0); setup(0x80,8,0,0,1); assert(ep0[0]==1);
    setup(0x21,11,0,0,0); assert(UEP0_CTRL==(RX_STALL|TX_STALL));
    setup(0x21,11,1,0,0); assert(UEP0_CTRL==(RX_STALL|TX_STALL));
    setup(0xa1,3,0,0,1); assert(UEP0_CTRL==(RX_STALL|TX_STALL));
    setup(0x21,10,0x0500,0,0);setup(0xa1,2,0,0,1);assert(ep0[0]==5);
    idle_elapsed=19;offer_report();assert((UEP1_CTRL&3)==TX_NAK);
    idle_elapsed=20;offer_report();assert((UEP1_CTRL&3)==TX_ACK);ack_in();assert(!idle_elapsed);
    setup(0x21,9,0x0200,0,1);ep0[0]=2;USB_RX_LEN=1;USB_INT_ST=0x40;transfer();
    assert(led_bits==2 && UEP0_T_LEN==0 && UEP0_CTRL==(TX_DATA1|RX_ACK|TX_ACK));
    USB_INT_ST=0; transfer(); /* repeated DATA1 OUT, TOG_OK=0 */
    assert(led_bits==2 && UEP0_T_LEN==0 && UEP0_CTRL==(TX_DATA1|RX_ACK|TX_ACK));
    USB_INT_ST=0x20; transfer(); /* status IN completed */
    setup(0xa1,1,0x0200,0,1);assert(ep0[0]==2);
    setup(2,3,0,0x81,0);assert(halted);
    setup(0x82,0,0,0x81,2);assert(ep0[0]==1);
    setup(2,1,0,0x81,0); offer_report();assert(!halted && !ep1[0] && !ep1[2]);
    setup(0,9,0,0,0); assert(!configuration && !queue_count);
    setup(0x21,10,0x0100,0,0);assert(UEP0_CTRL==(RX_STALL|TX_STALL));
    expect_idle_change();
    expect_storage();
    expect_pick();
    expect_multi();
    puts("PASS: physical switch reports, overlap, key-release guard and 12 s recovery.");
    puts("PASS: vendor HID, Ctrl+C and Command+C, persistent mapping, stale edits, interrupted writes, CRC recovery and rollovers.");
    printf("PASS: logo=0x%02X record=0x%02X AI=0x%02X; startup, bounce, overlap, hold, queue and release ACKs.\n",
           LOGO_USAGE, RECORD_USAGE, AI_USAGE);
    puts("PASS: report-only HID, boot request stalls, address timing, configuration, idle, LED OUT retry, halt and recovery.");
    puts("PASS: address/configured GET_STATUS, idle shortening, last-4-ms boundary, disabling and re-enabling idle reports.");
    return 0;
}
