"""Draw the cast at one texel per playfield pixel. Feet meet row 54."""
from pathlib import Path
from PIL import Image, ImageColor
import hero

ROOT = Path(__file__).resolve().parents[1] / 'data/art'
ink = dict(zip("#ghmwubBtTdsSLrRO", """
151419 28262b 4a4850 898983 eae0b9 241c20 432a24 75422a b57838 f1b558
853c27 c36739 ee9955 ffcd81 891d20 e3321d ff7231""".split()))
# Shadow, midtone, lit planes and narrow rim light.
fabric = [
    "102e3f 155772 268bad 57c5d0 ade6d2",
    "293025 4b5233 767942 a4a553 ddd47c",
    "39232a 71332a a6482e d86c38 ffad57",
    "212333 3e4152 62697d 939eaa ccd1bc",
    "382d28 776143 ac9263 dabe80 f9e1a3",
    "19272a 2d4640 526952 8c995e cdc783",
]

def stamp(x,y,pattern,flip=1):
    for j,row in enumerate(pattern.split('/')):
        for i,k in enumerate(row):
            if k!='.':
                cell.putpixel((x+i*flip,y+j), colors[k])

# Head plates share a neck anchor. The eye line is tucked under the brow.
front = (
    "..uBBssssBBu/"
    ".ubdsSSSSsdbu/"
    ".ubssSLSSssbu/"
    "sbbbbbssbbbbbd/"
    "Sddw#bSs#mbbds/"
    "sdsstSLsdssddd/"
    ".dsSSSLsSSsd/"
    "..sSSsdsSssd/"
    "..dssbbbsdd/"
    "...dsSSssbd/"
    "....bdbbbb")
profile = (
    "..ubbbtttsssd/"
    ".ubbbBsSSSLsd/"
    "ubbbbsSssSSss/"
    "ubbbSbssdubbbu/"
    "ubbSsBbSsbw#d/"
    ".bbdsbsSSstsd/"
    "..bbbsSLSSsSSd/"
    "...bbsSSssdd/"
    "....bdsssdbb/"
    ".....bdsSSsd/"
    "......bdddb")
quarter = (
    "..ubbbsssssb/"
    ".ubbbdsSSLSsb/"
    ".ubbdsSSSSSSd/"
    "ubbssbbbbsdubu/"
    "ubsdbmw#bSs#d/"
    ".bdsssttsLsds/"
    "..bsSSSSSLsssd/"
    "...bsSSssdsd/"
    "....bdssbbbd/"
    ".....dsSSssd/"
    "......bdddb")
rear = (
    "..uubbbbbbu/"
    ".ubBuubbBbbbu/"
    ".bbbBbbbbubbu/"
    "dbbubbbubbbubd/"
    "Sduububbuubuds/"
    "sdbbuuubbubuds/"
    ".dbubbuubuubd/"
    "..dbuubbuubd/"
    "...dsdbubds/"
    "...dsSSsdd/"
    "....dddsd")
hair = (
    ".....bub..bb/"
    "...bbBtBbbtBbu/"
    "..bBtTBtBtBBbbu/"
    ".btTTBttBBbBbbu/"
    ".bTBtBBbBBbbubu/"
    "btBBbbBbbubbubb/"
    "bBbbubbbubbuubbu")
helmet = (
    "......CCCCc/"
    "....CHHHCCcva/"
    "..CHHCCCcccvva/"
    ".CHCCcccvcvvaaa/"
    ".CCcccvvvcvvaaa/"
    "Cccvcvvavvvvaaaa/"
    "vvaaaagggaggggaa/"
    "ccvvvvaaaaaaaagg/"
    ".gggggggggggggg")
cap = (
    "....CCCCCCCCCC/"
    "..CHHCCCCcccvcva/"
    ".CHCCCccTtccvvvaa/"
    "CCcccvctwTcvvvaaaa/"
    ".cvvvvaTtTavaaaaa/"
    "..rRRRRRRRRRRrrr/"
    "..bTtTttttttttBb/"
    "..ugghhhhhgggguu/"
    "....uggggggguu")

def head(x,y,angle,role):
    back = angle<2
    stamp(x-7,y+6,(rear,rear,profile,quarter,front)[angle])
    if angle==1:
        stamp(x+2,y+9,"ubbbds/buSbsd/bdsbSs/ubdsSd/bbsssd/bddsd")
    if role==5:
        stamp(x-9,y-1,cap)
        stamp(x-5,y+13,".mmmmhhhm/mwhhmhhhmh")
    elif role==4:
        stamp(x-8,y+1,hair)
    else:
        stamp(x-8,y,helmet)
        if not back:
            stamp(x-7,y+8,".aaaaauuuuuuuuu")
        if angle in (1,2,3):
            stamp(x-8,y+6,"vcCCtBBvvvvaaaag/aaavvvvaaaaaaggg")
        if role==2:
            stamp(x-2,y+2,"..T./.TwT/..T")

# Independent boots, knees and thighs let the far leg lift behind the hip.
boot = "ahhggg/ghmhhg/ggghhg/ghhhgg/ggggghhg/ghhhhhhgg/#########"
def legs(step,side):
    for sign in (-1,1):
        reach=step*sign
        knee=32+sign*(5 if not side else 3)+(reach*6 if side else step)
        lift=4 if reach<0 else 0
        foot=knee+((-4 if reach<0 else 1) if side else sign*(1 if reach<0 else 2))
        for j in range(10):
            x=(knee*j+(32+sign*3)*(9-j))//9
            stamp(x-4,35+j-lift//2,(
                "avvccvva","avcccvva","acCccvva","cCCcvvaa","cCccvvaa",
                "ccvvvcva","vcCCccva","vvcCcvva","avvcvvva","aavvavaa")[j])
        for j in range(5):
            x=(foot*j+knee*(4-j))//4
            stamp(x-3,43+j-lift,("cccvvva","cCccvva","vcvvaaa","avvcvaa","gggggga")[j])
        d=1 if side else sign
        stamp(foot-3*d,47-lift,boot,d)

vest = (
    "...HHCC.......CCc/"
    "..CHCCccvvvvvccCcc/"
    ".CHCccvvvaavvcccvcv/"
    ".CCccvvvaaaavvvcvva/"
    ".Cccccvcvvvvvccvvva/"
    ".ccCccvcCCccccvvvaa/"
    "..vcCcccvcccvvvava/"
    "..vvcCccvvcvvvaava/"
    "..avvcccvcaaaavvva/"
    "..avvvavvvvvcvvvaa/"
    "..avvvcCCcccvvvaaa/"
    "..avcccvvvvvvaavaa/"
    "..vvvvaavvcvvvvaaa/"
    "..aaaaaaaaaaaaaaaa")
belt = "uggggggggggggggu/tTtBbgmwwmgbttBb/tBbbbgmggmgbBbbb/Bbubbgghhggbbubu"
arm = "..LLSSs/.LLSSSsd/LSSSSssd/SSSsdsd/sssSSsd/dsSSssd/.dsssd/.bsdss/.gghhg/.ghggg/..ggg"
hand = ".hmhg/ghhgg/ggggg/.ggg"

def torso(x,y,angle,role):
    stamp(x-10,y,vest)
    stamp(x-8,y+13,belt)
    if angle<2:
        for i in range(14):
            stamp(x+5-i,y+i,"btTBbu" if i%4 else "bTwTbu")
    else:
        stamp(x-4,y,"dssSSsdd/vdssssdva/avdssdav/.avddav/..avva/...aa")
        for i in range(12):
            stamp(x-8+i,y+i+1,"bTTBbu" if i%3 else "bttBbu")
    if role==5:
        for i in range(12):
            stamp(x+5-i,y+i,"tRRRr")
        for dx in (-11,6):
            stamp(x+dx,y,"TTwwTt/TtttBb")
    for d in (-1,1):
        stamp(x+d*7,y+2,arm,d)

# Wood stock, receiver, magazine and barrel are plotted along the firing axis.
def weapon(x,y,angle):
    if angle==0:
        stamp(x+9,y-14,"ghmmg/ggggg/.gmh/.ghg/.ghg/.ghg/.ghg/ghmhg/ghhhg/ggghg/ghghg/ghmhg/ghhhg/ggggg/gmhhg/ghggg")
        stamp(x+8,y+1,hand)
        return
    if angle==1:
        for i in range(18):
            stamp(x+5+i,y+4-i,"btBBbu" if i<4 else "ghmhgg" if i<10 else "ghgg" if i<16 else "gmhgg")
        stamp(x+10,y-4,".ghhg/gmhhgg/ghggg/gggg")
        stamp(x+17,y-13,".gh/hhg/gg")
        return

    # Forearm supporting the fore-end, in front of the far shoulder.
    if angle==2:
        stamp(x-8,y+3,"......gghhgg................g/"
                      "BtTTtBgmwmhhmhmhmhmhhgg....hg/"
                      "ttBBbbghhhghhhhghhghhhmmmmmmhmmmmhgg/"
                      "BBbbbugggghggggggggggghghhghhggggggg/"
                      "bbu...gghg.ugghhg................ggg/"
                      ".......hg....ghhg/"
                      "......ggg.....ghhg/"
                      "..............gggg")
        stamp(x+10,y+6,hand)
        stamp(x-13,y+5,".LLSss....ghh/LLSSSSSLSSghhg/SSSSSSSSssghgg/dsssssssdgggg/.dddddd")
        return
    for i in range(16):
        u=x-8+(i*5//4 if angle==3 else i//2)
        stamp(u,y+4+i,"btBBbu" if i<4 else "gmhhhgg" if i<9 else "ghmhg" if i<14 else "ghhggg")
    stamp(x-13,y+6,".LLSss....ghh/LLSSSSSLSSghhg/SSSSSSSSssghgg/dsssssssdgggg/.dddddd")
    if angle==3:
        stamp(x+7,y+7,"...sSSss/..sSLSSd/.sSSSsd/.dgghg/ghhgg/gggg")
        stamp(x+10,y+17,".hmmhg/mg##hg/hg##gg/.gggg")
    else:
        stamp(x+1,y+8,"........sSSss/......sSLSSsd/..gmhhSSSSsd/.ghghgssssd/gggggdddd")
        stamp(x-1,y+17,".hmmhg/mg##hg/hg##gg/.gggg")

def reach(x,y,dx,dy):
    # A bent elbow and a narrower wrist at the grenade.
    horizontal=abs(dx)>abs(dy)
    n=max(abs(dx),abs(dy))
    for i in range(n+1):
        bend=round(2*i*(n-i)*4/(n*n))
        u=x+round(dx*i/n)+(0 if horizontal else bend*(1 if dx>=0 else -1))
        v=y+round(dy*i/n)+(bend if horizontal else 0)
        row="LSsssd" if i<n//3 else "SSsd" if i<n//2 else "SLssd" if i<3*n//4 else "sssd"
        if horizontal:
            stamp(u,v-2,'/'.join(row))
        else:
            stamp(u-2,v,row)
    stamp(x+dx-2,y+dy-2,hand)

def draw(role,index):
    global cell,colors
    cell=Image.new("RGBA",(64,64))
    colors={k:ImageColor.getrgb('#'+v) for k,v in
            (ink | dict(zip("avcCH",fabric[role].split()))).items()}
    angle,stride=divmod(index,3)
    if index>=15:
        angle=1 if index>=26 else 4
        stride=1
    step=stride-1
    x=32+(2 if angle in (1,2,3) else 0)
    y=21+(stride==1)
    if role==0:
        colors={k:ImageColor.getrgb("#"+v) for k,v in hero.palette.items()}
        x+=step if angle in (0,4) else 0
        hero.draw(stamp,index,angle,step,x,y)
    else:
        legs(step,angle==2)
        torso(x,y,angle,role)
        if role==5:
            stamp(44,32,".TTwt/.tbbB/..Bb"+"/..tb"*17)
            stamp(41,32,hand)
        elif index<=15:
            weapon(x,y,angle)
    if index in (16,17,18,19,26,27,28,29):
        phase=index-(26 if index>=26 else 16)
        dx,dy=[(5,-12),(0,-19),(10,-10),(13,1)][phase]
        reach(x+10,y+5,dx,dy)
        if phase<2:
            stamp(x+8+dx,y+dy,"..mh/.mwwg/ghChg/gcvvg/.gag")
    elif index in (20,24):
        for d in (-1,1):
            reach(x+d*10,y+4,5*d,-14)
    elif index==25:
        stamp(x-12,y+7,"LLSSss...ghggghg...sSSL/SSSSSSSSSghhghhhsssSSS/dssssssssgTTTTggssssd/.dddddddgggttgggdddd")
    if role==0:
        hero.head(stamp,x,y,angle,step)
    else:
        head(x+(angle==2),y-14,angle,role)
    if role==5:
        for dx in (-13,7):
            stamp(x+dx,y+3,"Ccccvv/cccvva/cvcvva/vvccva/vvcvaa/avvvaa/.avvva/.avvaa")
        stamp(x-11,y+10,hand)
    if index in (21,22,23):
        # Single nearest-grid placement around the belt for the fall frames.
        drop=(0,1,1) if role==0 else (0,7,16)
        cell=cell.rotate((30,63,90)[index-21],center=(32,36),translate=(0,drop[index-21]))
    result=Image.new('RGBA',cell.size)
    for j in range(64):
        for i in range(64):
            if cell.getpixel((i,j))[3]:
                for dx,dy in ((1,0),(-1,0),(0,1),(0,-1)):
                    if 0<=i+dx<64 and 0<=j+dy<64:
                        result.putpixel((i+dx,j+dy),colors['#'])
    result.alpha_composite(cell)
    return result

sheet=Image.new("RGBA",(64*30,64*5))
for role in range(5):
    for col in range(30):
        sheet.alpha_composite(draw(role,col),(64*col,64*role))
sheet.save(ROOT/"troops.png")
officer=Image.new("RGBA",(128,64))
for col in range(2):
    officer.alpha_composite(draw(5,12+2*col),(col*64,0))
officer.save(ROOT/"general.png")
