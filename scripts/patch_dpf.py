"""Pinned DPF x86 ABI correction and compact, checked binary VST2 chunk dispatch.
Only used by this FL9 branch; the upstream library and existing VST3 branch
are otherwise unchanged. Fail closed if pinned source signatures change.
"""
from pathlib import Path
import sys
root=Path(sys.argv[1])
p=root/"distrho/src/xaymar-vst2/vst.h"
s=p.read_text()
assert s.count("int64_t p_int2,")==1
p.write_text(s.replace("int64_t p_int2,","intptr_t p_int2,"))
p=root/"distrho/src/DistrhoPluginVST2.cpp"
s=p.read_text()
start="        case VST_EFFECT_OPCODE_17: // get chunk\n"
end="       #endif // DISTRHO_PLUGIN_WANT_STATE"
a=s.index(start)
b=s.index(end,a)
assert s[a:b].count("case VST_EFFECT_OPCODE_18: // set chunk")==1
s=s[:a]+"""        case VST_EFFECT_OPCODE_17: // get chunk
        {
            extern intptr_t mashinaGetChunk(void*,void*);
            return mashinaGetChunk(fPlugin.getInstancePointer(),ptr);
        }
        case VST_EFFECT_OPCODE_18: // set chunk
        {
            extern intptr_t mashinaSetChunk(void*,intptr_t,const void*);
            return mashinaSetChunk(fPlugin.getInstancePointer(),value,ptr);
        }
"""+s[b:]
p.write_text(s)
