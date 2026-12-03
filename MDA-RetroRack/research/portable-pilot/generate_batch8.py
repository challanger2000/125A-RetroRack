"""Portable single-owner research kernels; retain arithmetic, isolate RNG."""
from pathlib import Path
import re
root=Path(__file__).resolve().parent
s=(root/'OriginalBatch8.hpp').read_text()
s=s.replace('namespace original_batch8 {','namespace batch8_dsp {')
s,n=re.subn(r'inline uint32_t reference_seed=1;\ninline int rand\(\)\{[^\n]*\}\n','',s);assert n==1
for e in ('VocInput','RezFilter'):
    s=s.replace('struct '+e+' {','struct '+e+' {\nuint32_t randomState=1;\nint rand(){randomState=randomState*214013u+2531011u;return int((randomState>>16)&32767u);}')
s=s.replace('float** inputs,float** outputs','const float* const* inputs,float* const* outputs')
s,n=re.subn(r'float\s*\*\s*(in[12])\s*=',r'const float* \1 =',s);assert n==6
for p in ('in1','in2','out1','out2'):
    s,n=re.subn(r'--'+p+r';\s*','',s);assert n==3
    s,n=re.subn(r'\*\+\+'+p+r'\b','*'+p+'++',s);assert n==4
(root/'Batch8DSP.hpp').write_text(s)
