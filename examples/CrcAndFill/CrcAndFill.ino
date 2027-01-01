#include <ESP32StreamAccel.h>
using namespace streamaccel;

// Caller-owned table: optional; the default uses a const built-in table.
static Crc32Table table;
alignas(4) static uint16_t pixels[8194];
static volatile uint32_t sink;

static uint32_t crcReference(const uint8_t* p, size_t n) {
    uint32_t c=~0u;
    while(n--) {
        c^=*p++;
        for(unsigned j=0;j<8;++j) c=(c>>1)^((c&1u)?0xedb88320u:0u);
    }
    return ~c;
}
static void bench() {
    constexpr size_t n=8192, reps=64, bytes=n*sizeof(uint16_t);
    uint32_t x=0x76543210u;
    pixels[0]=0x1234;
    for(size_t i=0;i<n;++i) {
        x^=x<<13; x^=x>>17; x^=x<<5; pixels[i+1]=uint16_t(x);
    }
    for(unsigned offset=0;offset<2;++offset) {
      const uint8_t* p=reinterpret_cast<const uint8_t*>(pixels+offset);
      const uint32_t expected=crcReference(p,bytes);
      for(unsigned k=0;k<2;++k) {
        const Crc32Table* t=k?&table:nullptr;
        uint32_t start=micros();
        for(size_t i=0;i<reps;++i) sink=crc32_ieee(p,bytes,0,t);
        uint32_t us=micros()-start;
        Serial.printf("CRC,%s,offset=%u,bytes=%u,us=%lu,MiB_s=%.3f,crc=%08lx,%s\n",
            k?"caller_table":"builtin_table",unsigned(offset*2),unsigned(bytes), (unsigned long)us,
            us?double(bytes*reps)*1000000.0/(1048576.0*us):0.0,
            (unsigned long)sink,sink==expected?"OK":"FAIL");
      }
    }
    for(unsigned offset=0;offset<2;++offset) {
        uint16_t* dst=pixels+offset;
        pixels[n+offset]=0xa55a;
        if(offset) pixels[0]=0xa55a;
        uint32_t start=micros();
        for(size_t i=0;i<reps;++i) fill565(dst,(i&1)?0xf81f:0x07e0,n);
        uint32_t us=micros()-start;
        bool ok=pixels[n+offset]==0xa55a && (!offset || pixels[0]==0xa55a);
        for(size_t i=0;i<n;++i) ok=ok && dst[i]==0xf81f;
        Serial.printf("FILL,offset=%u,pixels=%u,us=%lu,Mpix_s=%.3f,%s\n",
            unsigned(offset*2),unsigned(n),(unsigned long)us,
            us?double(n*reps)/us:0.0,ok?"OK":"FAIL");
    }
}

void setup() {
    Serial.begin(115200);
    delay(400);
    crc32_prepare(table);
    const char message[] = "123456789";
    uint32_t first = crc32_ieee(message, 4);
    uint32_t crc = crc32_ieee(message + 4, 5, first, &table);
    pixels[0] = pixels[66] = 0xa55a;
    fill565(pixels + 1, 0xf800, 65);
    bool ok = crc == 0xcbf43926u && pixels[0] == 0xa55a && pixels[66] == 0xa55a;
    for (size_t i=1;i<=65;++i) ok = ok && pixels[i] == 0xf800;
    Serial.printf("StreamAccel %s CRC=%08lx fill=%s\n", version,
                  (unsigned long)crc, ok ? "OK" : "FAIL");
    Serial.printf("# CrcAndFill revision=2 cpu=%u MHz\n", unsigned(ESP.getCpuFreqMHz()));
    if(ok) bench();
}
void loop() {}
