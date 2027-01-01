"""Remix player plates, in native screen pixels. Shared origin at the collar."""

palette = dict(zip("#ghmwubBtTdsSLrROavcCH", """
090912 22202a 45444f 888b97 e4edf0 271521 502124 8b4123 cf7330 ffbc62
793122 b75831 f59453 ffd28d 8f0d26 ed1b1b ff5d27 17271f 364b2a 697338 a7a64e e4d47b
""".split(), strict=True))

hair = (
    "......BBBt/"
    "...BBBttttBBb/"
    "..BtTttBBtttBb/"
    ".BtttBBbBBTBtBb/"
    "bBtBBbBBtbBbbBb/"
    "bBBbbBttbBbubbb/"
    "bbubBBbubbuubb")
faces = (
    "ubBuubbbBBbubu/"
    "sbbBbubBbbubbs/"
    "dubbbBbubbbbud/"
    ".ubuubbbubuub/"
    "..ubBbuubbub/"
    "..dubbuubbus/"
    "...dssddssd/"
    "....dSSssd",
    "ubbBbbubBbuubd/"
    "bbBbbubbbuSSbs/"
    "ubbBuubbdSLdSs/"
    ".ubbBbbbsdSSsd/"
    "..uubbubbdSSS/"
    "...dubbudsssd/"
    "...dssddssd/"
    "....dSSssd",
    "uubbubbbusuuu#/"
    "ubbbubSSdSsw#s/"
    "uubbdsSdsSSSLS/"
    ".ubbbsdssSLSss/"
    "..ubbddsSSSsd/"
    "...udssdsdubu/"
    "....dSsddSSs/"
    "....dsSsdss/",
    "ubbdsuubbdsuu#/"
    "ubSssSw#sSLw#s/"
    "ubdSdSSSSSLss/"
    ".ubsdssSSSSLs/"
    "..uddSSsssdS/"
    "...dsSdduuus/"
    "...dsssdSLs/"
    "....dssssd",
    "dbuubbssbbuuud/"
    "Ssdw#sSSsw#dsS/"
    "dssSSsSLsSSssd/"
    ".ddSSSSLsSSdd/"
    "..dsSSssdSsd/"
    "..dssuuuussd/"
    "...dsSLLSsd/"
    "....dssssd")

def head(p,x,y,a,step):
    x += (0,1,3,2,0)[a]
    y -= 14
    p(x-7,y+7+(a>=2),faces[a])
    p(x-7,y,hair)
    p(x-7,y+5,".rrRrr.RRr..rr/rROORRRROORRRR/rrRRRrrrrRRrrr")
    # Two ribbons stream behind the knot and flick up on the passing stride.
    k=x-(5 if a==0 else 7)
    p(k-11,y+3+step,"..rrRRrr/.rROORRRRrrr/rrr...rrORRr/.........rrr")
    p(k-8,y+7,".......rRr/....rrRRr/..rROORr/.RRRrr/rrr")
    p(k-1,y+5,"rRRr/ROOR/rRrr")

# Cargo folds, boot cuffs, steel toe highlights and tread.
boot = ".ghhgg/ghmmhg/ghhhgg/ggghhhgg/ghhhhmhhg/#gggggggg/#########"
sole = ".ahhhg/ghmmhg/gggghgg/ghhhghg/ggggggg/#h#hh#g/#######"

def legs(p,a,step):
    # Knee, foot and heel lift. The planted leg reaches past the hip while
    # the other heel comes up behind it, showing the tread from the back.
    strides=(
        (((29,30,5),(38,40,0)), ((27,25,0),(37,39,0)), ((26,24,0),(35,34,5))),
        (((30,27,4),(38,40,0)), ((27,25,0),(37,39,0)), ((27,23,0),(39,36,4))),
        (((39,41,0),(27,21,4)), ((28,26,0),(37,38,0)), ((27,21,4),(39,41,0))),
        (((29,24,4),(40,42,0)), ((27,25,0),(37,39,0)), ((26,23,0),(37,36,4))),
        (((29,28,4),(38,40,0)), ((27,25,0),(37,39,0)), ((26,24,0),(35,36,4))),
    )
    folds=("avcccvva","vcCCccva","vcCcvvaa","vccvavva","avvvcca",
           "avvcCca","vcCCcva","vccvvva","avvcca","avccva","avvcva","aavvaa")
    for n,(knee,foot,lift) in enumerate(strides[a][step+1]):
        sign=2*n-1
        hip=32+sign*3
        d=1 if a in (1,2) else sign
        shin=6-lift//2
        thigh=12-lift-shin
        for j in range(thigh+shin):
            if j<thigh:
                cx=hip+round((knee-hip)*j/thigh)
                row=folds[j*6//thigh]
            else:
                cx=knee+round((foot-knee)*(j-thigh)/shin)
                row=folds[6+(j-thigh)*6//shin]
            if (a in (1,2,3) and not n) or lift>=4:
                row=row.translate(str.maketrans("HCcv","Ccva"))
            p(cx-(len(row)//2)*d,35+j,row,d)
        p(foot-3*d,47-lift,sole if a==0 and lift else boot,d)

# The vest narrows below the ribs. Keep the arms clear of the belt.
vest=("...CCcva....avcCC/..CHCCccvvvvccCCcv/.CHCccvvvaavvcccvcv/"
      ".Ccccavccvvvvaavcva/.ccvvaavcCCccvvcvaa/..vcCCcvvvccvvvvaa/"
      "..vcccvavvvaavvcca/..avvvcccvaavvcva/...avcccvvccvvva/"
      "...avvvvcCccvvaa/....avcccvvvava/....avvvvvaavaa/....aaaaaaaaaaa")
shoulder=("..SSSs/.SLLLSs/SLSSSSsd/SSSssss/sSsdsssd/dssSSSsd/"
          ".dsSSssd/.dsssdd/..dssd/..ghhg/..gggg")
grip=(".hmhg/ghhhgg/ghgggg/.gggg")
def body(p,x,y,a,step):
    p(x-10,y,vest)
    if a<2:
        # Webbing and brass fasteners, no pack.
        for i in range(12):
            p(x+4-i,y+i+1,"bTtBb" if i%4 else "bTwTb")
        p(x-6,y+2,"vCv/.vCv/..vcv/...vv")
    else:
        p(x-5,y,"ddsSSSssd/dsSSSLssd/.dsssSsd/..ddssd/...ada")
        for i in range(10):
            p(x-8+i,y+i+2,"bTtBb" if i%4 else "bTwTb")
    p(24,34,"uggggggggggggggu/vccvbgmwwmgbccva/vvvabghmmhgbvvaa/aaaabggggggbaaaa")
    p(22,33,".vccv/vCCcva/cvavva/vcacca/avavva/.aaaa")
    p(38,34,".vcva/ccCvva/vavvaa/avava/.aaa")
    if a==2:
        p(x+6,y+2,shoulder)
    else:
        for d in (-1,1):
            p(x+d*7,y+1+d*step,shoulder,d)

def rifle(p,x,y,a,step):
    if a==0:
        # Foreshortened barrel, front sight and ribbed handguard.
        p(x+10,y-14,".hmhg/.gggg/..mh/..hh/..mh/.ggghg/.hmmhg/.ghgg/ghhhhg/gggggg/ghhhhg/gggggg/ghhhhg/gggggg/ghhhhg/gggggg")
        p(x+10,y-1,grip)
        p(x+9,y+3,".dSSs/ssSLs/sSSsd/dssd/.dd")
        return
    if a==1:
        for i in range(19):
            p(x+4+i,y+4-i,"#hmhhg#" if i<9 else "#hmh#" if i<16 else "#gmmhg")
        p(x+11,y-4,grip)
        p(x+12,y,".sSSs/SLSSsd/SSSssd/ssssd/dssd/dd")
        p(x+18,y-12,"hg/hh/gmhh")
        return
    if a==2:
        p(x+8,y+7,"...ssSSSSs/..sSLLSSss/.sSSSSssd/dsssssdd/.dddd")
        # Telescoping stock, carry handle, fore-end and curved magazine.
        p(x-9,y+1,(
            "........ghhhhg...........g/"
            "........g...hg..........ghg/"
            "gggggggghhmhhmhghhhhhhhhghg....ggg/"
            "ghhhgggghhhhghhghghghghghhmmmmmhmh/"
            "ggggg..ggggggggggggggggggggggggggg/"
            "gg......hg..gghhg/"
            "........gg...ghhg/"
            ".......gg....ghhhg/"
            "..............gggg"))
        p(x+12,y+6,grip)
    else:
        for i in range(16):
            p(x-7+(i*5//4 if a==3 else i//2),y+3+i,
              "#hmwhhg#" if i<6 else "#hmhhg#" if i<11 else "#ghhg#")
        p(x+(9 if a==3 else -1),y+16,".ghmhg/ghmmhhg/hm##ghg/gh##ggg/.ggggg")
        p(x+6,y+6+step,"....sSSss/...sSLSSd/..sSSSssd/.sSSsssd/dsssssdd/dssddd")
        p(x+(8 if a==3 else 3),y+9,grip)
    p(x-13,y+1+step,shoulder)
    p(x-13,y+6+step,".sSSss....ghh/sSLSSSSSSsghhg/SSSsssSSssghgg/dsssssssdgggg/.dddddd")
    p(x-1,y+6,grip)

def draw(p,index,a,step,x,y):
    legs(p,a,step)
    body(p,x,y,a,step)
    if index<=15:
        rifle(p,x,y,a,step)
