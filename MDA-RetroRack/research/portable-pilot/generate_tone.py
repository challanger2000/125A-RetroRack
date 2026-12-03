from pathlib import Path
import re
root=Path(__file__).resolve().parent
s=(root/'OriginalTestTone.hpp').read_text()
s=s.replace('namespace original_tone {','namespace tone_dsp {')
s,n=re.subn(r'inline uint32_t reference_seed=1;\ninline int rand\(\)\{[^\n]*\}\n','',s);assert n==1
s=s.replace('struct TestTone {','struct TestTone {\nuint32_t randomState=1;\nint rand(){randomState=randomState*214013u+2531011u;return int((randomState>>16)&32767u);}')
s=s.replace('float** inputs,float** outputs','const float* const* inputs,float* const* outputs')
s,n=re.subn(r'float\* (in[12]) =',r'const float* \1 =',s);assert n==2
for p in ('in1','in2','out1','out2'):
    s,n=re.subn(r'--'+p+r';\s*','',s);assert n==1
    s,n=re.subn(r'\*\+\+'+p+r'\b','*'+p+'++',s);assert n==1
(root/'TestToneDSP.hpp').write_text(s)
