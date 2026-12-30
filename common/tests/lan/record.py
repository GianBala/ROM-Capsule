import sys
from g3x import *
x=sys.argv[1].split(':');print(record(x[0],x[1],x[2],int(x[3]) if len(x)>3 and x[3] else 1))
