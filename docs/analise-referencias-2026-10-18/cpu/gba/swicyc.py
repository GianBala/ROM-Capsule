import struct, sys, collections
n=int(sys.argv[1]); a=struct.unpack(f"<{n}I",open("o_s/mc.bin","rb").read()); b=struct.unpack(f"<{n}I",open("o_s/oc.bin","rb").read())
import statistics
d=[x-y for x,y in zip(a,b)]
print("mGBA médio %.1f nosso médio %.1f; diferença média %.1f; mín %d máx %d; iguais %d/%d" % (statistics.mean(a), statistics.mean(b), statistics.mean(d), min(d), max(d), sum(1 for x in d if x==0), n))
