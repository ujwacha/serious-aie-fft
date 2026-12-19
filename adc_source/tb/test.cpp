// ---------------------------------------------------------------------------
// C-simulation check for adc_source.
//
// The hardware build feeds kernel_1.in_adc0 from this kernel instead of the
// testbench, so it has to reproduce the beats push_adc() used to write:
//
//   tb/work/adc.txt (chirp-major, 2048 cint16 samples per chirp)
//      -> DDR frame   word  c * 2048 + sample
//                     beat  c * 1024 + sample/2
//      -> 64-bit AXIS beat { sample[2b+1], sample[2b] }, TLAST on b == 1023
//
// The test stages adc.txt into the DDR buffer exactly as the host application
// must, runs the kernel, and compares every beat and every TLAST against the
// sequence the original testbench generated.
// ---------------------------------------------------------------------------

#include "../src/adc_source.h"

#include <cstdio>
#include <string>
#include <vector>

#include <sys/stat.h>
#include <unistd.h>

namespace {

struct Iq {
    int r;
    int i;
};

ap_uint<32> pack_iq(int r, int i) {
    ap_uint<32> w;
    w.range(15, 0) = (ap_uint<16>)(ap_int<16>)r;
    w.range(31, 16) = (ap_uint<16>)(ap_int<16>)i;
    return w;
}

// Walk up from the run directory until the shared ADC vector is found.
std::string find_adc_txt() {
    char buf[4096];
    if (!getcwd(buf, sizeof buf)) return std::string();
    std::string dir(buf);
    for (int i = 0; i < 12; ++i) {
        std::string p = dir + "/central-controller-element/tb/work/adc.txt";
        struct stat st;
        if (stat(p.c_str(), &st) == 0) return p;
        std::string::size_type slash = dir.find_last_of('/');
        if (slash == std::string::npos || slash == 0) break;
        dir.erase(slash);
    }
    return std::string();
}

bool read_iq(const std::string &path, std::vector<Iq> &out) {
    FILE *f = std::fopen(path.c_str(), "r");
    if (!f) return false;
    out.clear();
    int r = 0, i = 0;
    while (std::fscanf(f, "%d %d", &r, &i) == 2) out.push_back(Iq{r, i});
    std::fclose(f);
    return true;
}

int fail(const char *what, unsigned long at) {
    std::printf("FAIL: %s at beat %lu\n", what, at);
    return 1;
}

}  // namespace

int main() {
    std::string path = find_adc_txt();
    if (path.empty()) {
        std::printf("SKIP: central-controller-element/tb/work/adc.txt not found\n");
        return 0;
    }

    std::vector<Iq> adc;
    if (!read_iq(path, adc)) {
        std::printf("FAIL: cannot read %s\n", path.c_str());
        return 1;
    }
    if (adc.empty() || adc.size() % kAdcSamplesPerChirp != 0) {
        std::printf("FAIL: adc.txt is not a whole number of chirps\n");
        return 1;
    }

    unsigned chirps = (unsigned)(adc.size() / kAdcSamplesPerChirp);
    if (chirps > (unsigned)kAdcChirps) chirps = kAdcChirps;

    // Stage the frame in the DDR buffer, as the host does before a run.
    std::vector<ap_uint<64>> frame((std::size_t)chirps * kAdcBeatsPerChirp);
    for (unsigned c = 0; c < chirps; ++c) {
        for (int b = 0; b < kAdcBeatsPerChirp; ++b) {
            const Iq &lo = adc[(std::size_t)c * kAdcSamplesPerChirp + 2 * b];
            const Iq &hi = adc[(std::size_t)c * kAdcSamplesPerChirp + 2 * b + 1];
            ap_uint<64> beat = pack_iq(lo.r, lo.i);
            beat.range(63, 32) = pack_iq(hi.r, hi.i);
            frame[(std::size_t)c * kAdcBeatsPerChirp + b] = beat;
        }
    }

    hls::stream<pkt_adc> out_adc;
    adc_source(frame.data(), out_adc, chirps);

    const unsigned long total = (unsigned long)chirps * kAdcBeatsPerChirp;
    if (out_adc.size() != total) {
        std::printf("FAIL: produced %d beats, expected %lu\n",
                    (int)out_adc.size(), total);
        return 1;
    }

    for (unsigned long n = 0; n < total; ++n) {
        pkt_adc p = out_adc.read();
        if (p.data != frame[n]) return fail("payload mismatch", n);

        // TLAST belongs to the last beat of every chirp, nowhere else.
        bool expected_last = (n % kAdcBeatsPerChirp) == kAdcBeatsPerChirp - 1;
        if (p.last.to_bool() != expected_last) return fail("TLAST mismatch", n);
    }

    std::printf("adc_source: %u chirps x %d beats match adc.txt\n", chirps,
                kAdcBeatsPerChirp);
    std::printf("RESULT: PASS\n");
    return 0;
}
