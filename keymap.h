/* CH552 Data Flash. v2 prefix = 3 modifier/usage pairs. Then 5 more
 * ordinary usages per slot, left packed, with zero padding. */
#define MAP_BYTES 6
#define EXT_BYTES 21
#define JOURNAL_SLOTS 5
#define RECORD_BYTES 24
#define COMMIT_MARK 0xb6
#define CHORD_ID 0x25
#define CHORD_VERSION 2
#define CHORD_LENGTH (3 + EXT_BYTES)
#ifdef HOST_TEST
#define XRAM
#else
#define XRAM __xdata
#endif
#define FEATURE_VERSION 1
#define FEATURE_ID 0x21
#define FEATURE_LENGTH (3 + MAP_BYTES)
static FLASH uint8_t default_map[MAP_BYTES] = {0, LOGO_USAGE, 0, RECORD_USAGE, 0, AI_USAGE};
static XRAM uint8_t keymap[EXT_BYTES], stage[EXT_BYTES], current_extra[5];
static uint8_t revision, active_slot, legacy_loaded;
#ifdef HOST_TEST
static uint8_t mock_flash[128];
static int mock_write_budget = -1;
static uint8_t data_read(uint8_t address) { return mock_flash[address]; }
static uint8_t data_write(uint8_t address, uint8_t value) {
    if (!mock_write_budget) return 0;
    if (mock_write_budget>0) --mock_write_budget;
    mock_flash[address]=value;
    return 1;
}
#else
static uint8_t data_read(uint8_t address) {
    ROM_ADDR_H=0xc0; ROM_ADDR_L=address<<1;
    ROM_CTRL=0x8e;
    return ROM_DATA_L;
}
static uint8_t data_write(uint8_t address, uint8_t value) {
    uint8_t status;
    if (data_read(address)==value) return 1;
    ROM_DATA_L=value;
    SAFE_MOD=0x55; SAFE_MOD=0xaa;
    GLOBAL_CFG=(GLOBAL_CFG & ~0x08) | 0x04;  /* only the data region is writable */
    SAFE_MOD=0;
    ROM_CTRL=0x9a;
    status=ROM_CTRL;
    SAFE_MOD=0x55; SAFE_MOD=0xaa;
    GLOBAL_CFG &= ~0x0c;
    SAFE_MOD=0;
    return (status & 0x42)==0x40 && data_read(address)==value;
}
#endif
static uint8_t crc_byte(uint8_t crc, uint8_t value) {
    uint8_t i;
    crc ^= value;
    for (i=0; i<8; ++i) crc=(crc<<1)^((crc & 0x80) ? 7 : 0);
    return crc;
}
static uint8_t validate_usage(uint8_t usage) {
    return usage >= 4 && usage <= KEYBOARD_USAGE_MAX;
}
static uint8_t has_chords(void) {
    return keymap[6] || keymap[11] || keymap[16];
}
static uint8_t valid_stage(void) {
    uint8_t k,i,j,base,v,first;
    for (k=0;k<3;++k) {
        first=stage[2*k+1];
        if (!validate_usage(first)) return 0;
        base=MAP_BYTES+5*k;
        for (i=base;i<base+5;++i) {
            v=stage[i];
            if (!v) continue;
            if (!validate_usage(v) || v==first || (i>base && !stage[i-1])) return 0;
            for (j=base;j<i;++j) if (stage[j]==v) return 0;
        }
    }
    return 1;
}
static void accept_stage(uint8_t slot,uint8_t seq) {
    uint8_t i;
    for (i=0;i<EXT_BYTES;++i) keymap[i]=stage[i];
    active_slot=slot;
    revision=seq;
}
static void scan_journal(uint8_t legacy) {
    uint8_t i,slot,base,seq,crc,age;
    uint8_t count=legacy ? MAP_BYTES : EXT_BYTES;
    uint8_t limit=legacy ? 12 : JOURNAL_SLOTS;
    for (slot=0;slot<limit;++slot) {
        base=slot*(count+3);
        if (data_read(base)!=(legacy ? 0xa5 : COMMIT_MARK)) continue;
        seq=data_read(base+1);
        age=seq-revision;
        if (active_slot!=0xff && (!age || age>=128)) continue;
        crc=crc_byte(legacy ? 0x7b : 0x36,seq);
        for (i=0;i<count;++i) {
            stage[i]=data_read(base+2+i);
            crc=crc_byte(crc,stage[i]);
        }
        for (;i<EXT_BYTES;++i) stage[i]=0;
        if (crc!=data_read(base+2+count) || !valid_stage()) continue;
        accept_stage(slot,seq);
        legacy_loaded=legacy;
    }
}
static void load_map(void) {
    uint8_t i;
    active_slot=0xff; revision=legacy_loaded=0;
    for (i=0;i<EXT_BYTES;++i) keymap[i]=i<MAP_BYTES ? default_map[i] : 0;
    scan_journal(0);
    if (active_slot==0xff) scan_journal(1);
}
static uint8_t save_map(uint8_t wide) {
    uint8_t i,changed=0,slot,base,seq=revision+1,crc=crc_byte(0x36,seq);
    if (USB_RX_LEN!=(wide ? CHORD_LENGTH : FEATURE_LENGTH) ||
        ep0[0]!=(wide ? CHORD_ID : FEATURE_ID) ||
        ep0[1]!=(wide ? CHORD_VERSION : FEATURE_VERSION) ||
        ep0[2]!=revision || (!wide && has_chords())) return 0;
    for (i=0;i<EXT_BYTES;++i) {
        stage[i]=(wide || i<MAP_BYTES) ? ep0[3+i] : 0;
        if (stage[i]!=keymap[i]) changed=1;
        crc=crc_byte(crc,stage[i]);
    }
    if (!valid_stage()) return 0;
    if (!changed) return 1;
    /* First migration must never overwrite the latest 9-byte record. */
    if (legacy_loaded) slot=active_slot<10 ? 4 : 0;
    else slot=(active_slot==0xff || active_slot+1==JOURNAL_SLOTS) ? 0 : active_slot+1;
    base=slot*RECORD_BYTES;
    if (!data_write(base,0) || !data_write(base+1,seq)) return 0;
    for (i=0;i<EXT_BYTES;++i) if (!data_write(base+2+i,stage[i])) return 0;
    if (!data_write(base+RECORD_BYTES-1,crc) || !data_write(base,COMMIT_MARK)) return 0;
    accept_stage(slot,seq); legacy_loaded=0;
    return 1;
}
