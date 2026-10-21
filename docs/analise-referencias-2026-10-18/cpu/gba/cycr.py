import sys, struct
d, n, steps = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
a = struct.unpack(f"<{n*steps}I", open(f"{d}/mc.bin","rb").read()); b = struct.unpack(f"<{n*steps}I", open(f"{d}/oc.bin","rb").read())
sm = sum(a[s*steps+steps-1] for s in range(n)); so = sum(b[s*steps+steps-1] for s in range(n))
print(f"soma mGBA={sm} nosso={so} razão nosso/mGBA={so/sm:.4f}")
