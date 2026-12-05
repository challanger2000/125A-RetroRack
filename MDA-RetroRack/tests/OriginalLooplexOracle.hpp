// Original mda Looplex routine, Paul Kellett (MIT).
// Source blob 324b856acb4023ef2d2de4da42dffdaa9828156e.
// Only change to processing body: rand() -> deterministic MSVC-compatible
// private RNG. No event inputs; timer, allocation and VST2 wrapper omitted.
#pragma once
#include <vector>
#include <cstdint>
#include <limits>
namespace original_looplex {
using VstInt32=std::int32_t;
struct Reference {
    static constexpr VstInt32 EVENTS_DONE=std::numeric_limits<VstInt32>::max();
    std::vector<short> buffer;
    VstInt32 bufmax,bufpos=0,buflen=0,status=0,recreq=0,bypassed=0,bypass=0;
    VstInt32 notes[1]{EVENTS_DONE};
    float in_mix=2.f,in_pan=.5f,feedback=1.f,out_mix=.000030517578f,modwhl=1.f;
    std::uint32_t seed=1;
    explicit Reference(unsigned rate):buffer(std::size_t(rate)*20+10),bufmax(VstInt32(rate*20)){}
    int referenceRand(){seed=seed*214013u+2531011u;return int((seed>>16)&32767u);}
    void controls(float input,float pan,float fb,float output){
        in_mix=2.f*input*input;in_pan=pan;feedback=fb;out_mix=.000030517578f*output*output;
    }
void processReplacing(float** inputs, float** outputs, VstInt32 sampleFrames)
{
    float* in1 = inputs[0];
    float* in2 = inputs[1];
    float* out1 = outputs[0];
    float* out2 = outputs[1];
    VstInt32 event = 0, frame = 0, frames;
    float l, r, dl, dr, d0 = 0.0f, d1;
    float imix = in_mix, ipan = in_pan, omix = out_mix, fb = feedback * modwhl;
    VstInt32 x;

    if ((bypassed = bypass)) return;

    while (frame < sampleFrames)
    {
        frames = notes[event++];
        if (frames > sampleFrames) frames = sampleFrames;
        frames -= frame;
        frame += frames;

        while (--frames >= 0)
        {
            l = *in1++;
            r = *in2++;

            //input mix
            r *= imix * ipan;
            l *= imix - ipan * imix;

            if (recreq == 1 && status == 0) status = 1; //first pass
            if (recreq == 0 && status == 1) status = 2; //later pass

            if (status)
            {
                //dither
                d1 = d0;
#if WIN32
                d0 = 0.000061f * (float)(referenceRand() - 16384);
#else
                d0 = 0.000061f * (float)((referenceRand() & 32767) - 16384);
#endif

                //left delay
                dl = fb * (float)buffer[bufpos];
                if (recreq)
                {
                    x = (VstInt32)(32768.0f * l + dl + d0 - d1 + 100000.5f) - 100000;
                    if (x > 32767) x = 32767; else if (x < -32768) x = -32768;
                    buffer[bufpos] = (short)x;
                }
                bufpos++;

                //right delay
                dr = fb * (float)buffer[bufpos];
                if (recreq)
                {
                    x = (VstInt32)(32768.0f * r + dr - d0 + d1 + 100000.5f) - 100000;
                    if (x > 32767) x = 32767; else if (x < -32768) x = -32768;
                    buffer[bufpos] = (short)x;
                }
                bufpos++;

                //looping
                if (bufpos >= bufmax)
                {
                    buflen = bufmax;
                    bufpos -= buflen;
                    status = 2;
                }
                else
                {
                    if (status == 1) buflen = bufpos; else if (bufpos >= buflen) bufpos -= buflen;
                }

                //output
                l += omix * dl;
                r += omix * dr;
            }

            *out1++ = l;
            *out2++ = r;
        }

        if (frame < sampleFrames)
        {
            VstInt32 note = notes[event++];
            //VstInt32 vel  = notes[event++];

            if (note == 2)
            {
                bufpos = 0; //resync
            }
            else if (note == 1)
            {
                if (recreq) recreq = 0; else recreq = 1; //toggle recording
            }
        }
    }
    notes[0] = EVENTS_DONE;  //mark events buffer as done
}
};
}
