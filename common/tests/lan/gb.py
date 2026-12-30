# leitura de tela (mapa de tiles) e memoria das geracoes 1 e 2
from cabo import *
CH={0x7F:' ',0xED:'>',0xEE:'v',0xE6:'?',0xE7:'!',0xE8:'.',0xF2:'.',0xF3:'/',0xF4:',',0xE3:'-',0xBA:'e',0x9C:':',0xE0:"'",0xE1:'P',0xE2:'M',0xBD:"'s",0xEC:'^',0x6D:':'}
CH.update({0x80+i:c for i,c in enumerate('ABCDEFGHIJKLMNOPQRSTUVWXYZ')});CH.update({0xA0+i:c for i,c in enumerate('abcdefghijklmnopqrstuvwxyz')});CH.update({0xF6+i:c for i,c in enumerate('0123456789')})
TM={1:0xC3A0,2:0xC3A0}
def tela(g):
    b=g.m((0xC4A0 if g.nome=='Crystal' else 0xC3A0,360))[0]
    return [''.join(CH.get(x,'_') for x in b[r*20:r*20+20]) for r in range(18)]
def mostra(t):return '\n'.join('|'+l+'|' for l in t if l.strip(' _'))
