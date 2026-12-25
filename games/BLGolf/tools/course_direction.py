"""Art direction for the 25 courses: deliberately illustrated, not GIS colors.

Each course has its own palette, foliage silhouettes, horizon composition and
18-hole pacing sheet. These are editable art decisions, not inferred botany.
The real routes remain the composition's backbone. Gameplay surfaces and
decorative mowing polygons are baked together on the desktop.
"""
from __future__ import annotations
import math, random
from sd_art import Canvas, INK, WHITE, DARK, GRASS, LIGHT, CHROME, HOT, PLUM, GOLD, ORANGE, VIOLET, NIGHT, PEACH, AQUA

# rough, fairway, green, woodland shade, sky, water, reflected light
# Recipe characters: O open landing, G framing grove, S sculpted sand,
# W water focal point, C coastal carry, H heath, P intimate putting approach.
ROWS = [
 ('pine_valley','Pine cathedral','pine','ridge',(0x162,0x3B3,0x9E4,0x625,0x213,0x469,0x9DE),'GSGSGOGGSGSOGSGGSP',32,3.5),
 ('cypress_point','Cypress at sunset','cypress','ocean',(0x175,0x3B8,0x9E9,0x936,0x324,0x47B,0xADE),'GGSOGGGGSSSSSCCCGP',30,3.0),
 ('st_andrews_old','Golden links','gorse','town',(0x574,0x8B5,0xDEA,0x465,0x345,0x48A,0x9DE),'OOOSOOSOOSOOSOOSOP',16,4.5),
 ('royal_county_down','Mourne mist','gorse','mountain',(0x365,0x6B6,0xCE8,0x457,0x346,0x57A,0xBDE),'HSHSHOHSHSHOHSHHSP',23,4.0),
 ('shinnecock_hills','Copper fescue','scrub','dunes',(0x674,0x9B5,0xEE9,0x655,0x446,0x58A,0xACE),'OSSOHOSSOSHOOSSSOP',19,4.0),
 ('national_golf_links','Windmill gold','oak','windmill',(0x574,0x9B6,0xED9,0x645,0x435,0x479,0xADE),'GOSOSGOSOGOSSGOSOP',24,3.5),
 ('royal_melbourne_west','Silver gum','gum','heath',(0x475,0x8B7,0xDEB,0x456,0x345,0x58A,0xACD),'GSSOGSSGOGSSOGSGSP',29,3.0),
 ('augusta_national','Azalea garden','azalea','garden',(0x264,0x5C6,0xCF8,0x345,0x435,0x39A,0x9EF),'GGPGWGOGGWWWGPGGGP',32,4.0),
 ('oakmont','Emerald avenues','oak','town',(0x374,0x7B5,0xDE8,0x355,0x345,0x48A,0xAEE),'OSOSOSSOOSSSOSOSOP',23,4.0),
 ('sand_hills','Prairie amber','scrub','dunes',(0x775,0xAB6,0xFEA,0x765,0x546,0x68A,0xBDE),'SSOSSSOSOSSSOSSSOP',17,4.5),
 ('muirfield','Rose dusk links','gorse','coast',(0x575,0x9B7,0xEEA,0x656,0x536,0x58B,0xADE),'OSHOSOSHOSOSHOSOSP',18,4.0),
 ('royal_dornoch','Highland heather','heather','mountain',(0x465,0x8B7,0xDEB,0x657,0x456,0x58A,0xBDE),'HSHOHSHOHSHOHSHHSP',24,3.5),
 ('merion_east','Orchard light','oak','village',(0x473,0x8B5,0xED8,0x554,0x435,0x479,0xADE),'GGSGPGGSGPGGSGGSGP',32,3.5),
 ('royal_portrush','Atlantic jade','gorse','cliffs',(0x365,0x7B8,0xCFA,0x456,0x345,0x48B,0x9EF),'HSCOSHOSHSCOSHOCSP',22,3.5),
 ('pebble_beach','Pacific afternoon','cypress','cliffs',(0x375,0x6C8,0xCFA,0x356,0x346,0x39B,0x9EF),'GGCCGGCCCGGGGCCGCP',29,3.5),
 ('fishers_island','Island blue','cedar','islands',(0x475,0x8B8,0xDEA,0x456,0x456,0x58B,0xBEF),'GWCWOGCWGOWCCGWCWP',26,3.5),
 ('chicago_golf_club','Prairie estate','oak','estate',(0x574,0x9B6,0xEE9,0x555,0x445,0x58A,0xBDE),'OGOSOGOSOGOSOGOSOP',24,4.5),
 ('turnberry_ailsa','Lighthouse coast','gorse','lighthouse',(0x575,0x9C7,0xEEA,0x556,0x546,0x58B,0xCEF),'HOSHSCCCCCOSHOSHCP',20,3.5),
 ('tara_iti','Turquoise dunes','scrub','lagoon',(0x685,0xAB7,0xFEB,0x566,0x456,0x39A,0xAEF),'SSWCSOSCSWSSCOSCSP',17,4.0),
 ('pinehurst_no2','Longleaf copper','longleaf','pines',(0x674,0xAB5,0xFE9,0x654,0x536,0x58A,0xBDE),'GSGSSGSGGSSGSGSSGP',32,3.5),
 ('los_angeles_north','California gold','sycamore','city',(0x685,0xAB7,0xFEC,0x665,0x556,0x68B,0xCEF),'GSHGOSHGSGHOGSHGSP',28,4.0),
 ('sunningdale_old','Purple heath','heather','forest',(0x475,0x8B6,0xDEA,0x647,0x436,0x58A,0xBDE),'GHSGHGSHGHGSHGHSGP',32,3.5),
 ('friars_head','Seaside pines','pine','headland',(0x574,0x9B6,0xED9,0x555,0x446,0x48A,0xADE),'GSGSSGSSGCGSCGSSCP',31,3.5),
 ('kingston_heath','Ochre heathland','gum','heath',(0x684,0xAB6,0xFEA,0x665,0x545,0x58A,0xBDE),'GSSHGSSHSGSSHGSHGP',28,3.5),
 ('north_berwick_west','Bass Rock light','gorse','rock',(0x575,0x9B7,0xEEB,0x557,0x456,0x58B,0xCEF),'OCSCOSHCSCOSCOCSCP',17,4.0),
]
PROFILES={}
for i,(key,title,tree,landmark,palette,sequence,count,rounding) in enumerate(ROWS):
    assert len(sequence)==18,(key,sequence)
    PROFILES[key]=dict(id=key,title=title,tree=tree,landmark=landmark,palette=list(palette),
                      sequence=sequence,trees=count,rounding=rounding,seed=301+i*173)
    # Sand has its own creamy body / warm lip instead of borrowing neon orange.
    PROFILES[key]['palette'] += [0xEDA,0xB85] if tree in ('scrub','longleaf','gum') else [0xEEC,0xBA7]
    if key=='tara_iti':PROFILES[key]['palette'][-2:]=[0xFFE,0xDC9]

# Individually called-out compositions: deliberate exceptions to the pacing
# sheet. The active hazard remains, while its surroundings get more breathing
# room. Values are metres except relief and tree counts.
HOLES={
 ('pine_valley',1):dict(context=48,rounding=5,grove=32),
 ('pine_valley',5):dict(context=42,rounding=4,grove=28),
 ('pine_valley',8):dict(context=42,bunker_round=5,grove=26),
 ('pine_valley',11):dict(context=42,bunker_round=5,grove=28),
 ('cypress_point',15):dict(context=40,grove=12,relief=.30),
 ('cypress_point',16):dict(context=46,grove=14,relief=.32),
 ('cypress_point',17):dict(context=44,grove=18),
 ('st_andrews_old',1):dict(context=46,grove=10),
 ('st_andrews_old',7):dict(context=52,grove=8),
 ('st_andrews_old',11):dict(context=46,grove=8),
 ('st_andrews_old',17):dict(context=46,grove=12),
 ('augusta_national',12):dict(context=38,grove=28,rounding=2),
 ('augusta_national',13):dict(context=42,grove=32,rounding=3),
 ('augusta_national',15):dict(context=42,grove=28,rounding=2),
 ('augusta_national',9):dict(grove=24,side=-1),
 ('augusta_national',10):dict(grove=26,side=1),
 ('pebble_beach',7):dict(context=36,grove=10,relief=.28),
 ('pebble_beach',8):dict(context=42,grove=18,relief=.32),
 ('pebble_beach',18):dict(context=46,grove=24),
 ('turnberry_ailsa',7):dict(context=38,grove=12,rounding=5),
 ('turnberry_ailsa',9):dict(context=42,grove=10,relief=.30),
 ('tara_iti',1):dict(context=40,grove=12,rounding=6),
 ('tara_iti',17):dict(context=40,grove=10,rounding=6),
 ('tara_iti',4):dict(context=38,bunker_round=9,bunker_min=140),
 ('tara_iti',7):dict(context=38,bunker_round=9,bunker_min=140),
 ('tara_iti',10):dict(context=38,bunker_round=9,bunker_min=140),
 ('tara_iti',13):dict(context=38,bunker_round=9,bunker_min=140),
 ('friars_head',1):dict(context=40,bunker_round=6),
 ('friars_head',2):dict(context=40,bunker_round=6),
 ('friars_head',10):dict(context=40,bunker_round=6),
 ('north_berwick_west',15):dict(context=40,grove=10,rounding=3),
}

def direction(course_id,number):
    p=PROFILES[course_id]; beat=p['sequence'][number-1]
    d=dict(beat=beat,context=52 if beat=='G' else 46,rounding=p['rounding'],
           grove=p['trees'] if beat in 'GHP' else max(8,p['trees']-6),
           relief=.42, stripe=14 if beat in 'OP' else 17, fringe=4.5,
           bunker_min=28, bunker_round=3, side=(-1 if number%3==1 else 1))
    if course_id=='tara_iti':
        d.update(bunker_min=100,bunker_round=7)
    d.update(HOLES.get((course_id,number),{}))
    return d

def _leaf_cluster(c,mask,x,y,rx,ry):
    """A whole lit bough, with a narrow checker seam instead of leaf noise."""
    mask.ellipse(x,y,rx,ry,GRASS)
    def shade(px,py,points):
        light=(px+.5-x)/rx*.48+(py+.5-y)/ry*.76
        if light<-.28:return LIGHT
        if light<-.08 and (px+py)&1:return LIGHT
        if light>.55:return DARK
        if light>.37 and not (px+py)&1:return DARK
        return GRASS
    c.ellipse(x,y,rx,ry,shade)
    for dx in range(-max(1,rx-2),max(1,rx-2)):
        if c.get(x+dx,y+ry-2):c.pixel(x+dx,y+ry-2,DARK)


def tree_sprite(profile,variant):
    """Sculpted crowns, readable branches and final-pixel contour lighting."""
    c=Canvas(16,32,INK);crown=Canvas(16,32,INK);mask=Canvas(16,32,INK)
    kind=profile['tree'];lean=1 if variant==0 else -1
    # Roots and forks remain visible through deliberate gaps in the crown.
    c.poly(((5,31),(7,27),(7,14),(9,11),(10,13),(9,27),(12,31)),PLUM)
    c.line(7,29,8,15,ORANGE);c.line(7,29,5,30,ORANGE)
    c.pixel(7,25,PEACH);c.pixel(8,20,PEACH)
    if kind in ('pine','cedar'):
        boughs=((7+lean,2,9,4),(8,7,16,6),(8-lean,13,24,7))
        if kind=='cedar':boughs=((8,2,10,3),(7+lean,7,17,5),(8,13,25,6))
        for x,top,bottom,w in boughs:
            pts=((x,top),(x+1,top),(x+w,bottom-2),(x+w-2,bottom-2),
                 (x+w-1,bottom),(x+1,bottom-1),(x-2,bottom),(x-w,bottom-1))
            crown.poly(pts,GRASS);mask.poly(pts,GRASS)
            crown.poly(((x,top+1),(x+1,bottom-4),(x-w+2,bottom-2)),LIGHT)
            crown.poly(((x+2,top+5),(x+w,bottom-2),(x+w-1,bottom),
                        (x+1,bottom-1)),DARK)
            crown.line(x-w+2,bottom-1,x+1,bottom-2,DARK)
            crown.pixel(x-2,bottom-4,GRASS);crown.pixel(x-1,bottom-5,GRASS)
    else:
        if kind=='longleaf':
            c.line(8,20,3,11,PLUM);c.line(8,22,12,14,PLUM)
            lobes=((11,12,4,4),(4,11,4,4),(10,7,5,4),(5,5,4,4)) if not variant else (
                   (4,14,4,3),(11,12,4,4),(5,7,5,4),(10,5,4,4))
        elif kind=='cypress':
            c.line(8,23,3,13,PLUM);c.line(8,18,13,9,PLUM)
            c.line(7,20,3,14,ORANGE)
            lobes=((11,17,4,3),(4,13,4,4),(11,8,4,4),(7,5,5,3)) if not variant else (
                   (4,18,4,3),(10,13,5,3),(4,8,4,4),(9,5,5,3))
        elif kind=='gum':
            c.line(8,24,3,12,PLUM);c.line(8,19,12,8,PLUM)
            c.line(8,27,8,17,PEACH);c.line(8,20,11,12,ORANGE)
            lobes=((11,16,4,4),(4,12,4,4),(11,7,4,4),(6,5,4,3)) if not variant else (
                   (4,19,4,3),(12,11,4,4),(4,9,4,4),(9,4,4,3))
        elif kind in ('gorse','scrub','heather'):
            lobes=((4,26,4,4),(11,26,4,4),(5,20,5,5),(11,20,4,5),(8+lean,15,4,5))
        elif kind=='sycamore':
            c.line(8,26,3,15,PLUM);c.line(8,23,13,14,PLUM)
            c.line(8,29,8,19,PEACH)
            lobes=((4,17,4,4),(11,17,4,4),(4,10,4,5),(11,10,4,5),(8+lean,5,4,4))
        else:
            lobes=((4,18,4,4),(10,19,5,4),(4,11,4,5),(11,12,4,5),(8+lean,6,5,5))
        for x,y,rx,ry in lobes:_leaf_cluster(crown,mask,x,y,rx,ry)
    # One-pixel silhouette; a facing rim never thickens a whole bough.
    for y in range(31):
        for x in range(16):
            if not mask.get(x,y):continue
            exposed=not mask.get(x,y-1) or not mask.get(x-1,y)
            below=not mask.get(x,y+1);right=not mask.get(x+1,y)
            col=crown.get(x,y)
            if below or right:col=DARK if x<9 else PLUM
            elif exposed:col=GRASS
            c.pixel(x,y,col)
    if kind in ('azalea','heather','gorse'):
        flower=HOT if kind in ('azalea','heather') else GOLD
        blooms=((3,12),(9,6),(11,16),(5,19)) if kind=='azalea' else (
                (4,20),(9,14),(11,24),(6,27))
        for x,y in blooms:
            x+=variant
            if mask.get(x,y) and mask.get(x+1,y):
                c.rect(x,y,2,1,flower)
                if mask.get(x,y-1):c.pixel(x,y-1,PEACH)
                if mask.get(x+1,y+1):c.pixel(x+1,y+1,flower)
    c.rect(5,31,7,1,PLUM)
    c.pixel(4,30,DARK);c.pixel(11,29,DARK);c.pixel(12,30,GRASS)
    return c


def _cloud(c,x,y,w):
    """Shaped cumulus: broad shadow and a connected silver upper rim."""
    c.ellipse(x+w//2,y+1,max(3,w//2),2,PLUM)
    c.ellipse(x+w//3,y,3,2,PLUM);c.ellipse(x+2*w//3,y,4,2,PLUM)
    c.line(x+w//3-1,y-2,x+w//3+1,y-2,CHROME)
    c.line(x+2*w//3-1,y-2,x+2*w//3+2,y-2,CHROME)
    c.rect(x+2,y+2,max(2,w-4),1,NIGHT)


def _horizon_tree(c,x,base,h,kind,body=DARK):
    """Irregular groupings share a silhouette grammar, not a picket fence."""
    c.line(x,base,x,base-h,body)
    if kind in ('pine','cedar','longleaf'):
        if kind=='longleaf':
            c.ellipse(x,base-h+1,3,2,body)
            c.pixel(x-1,base-h,GRASS if body==DARK else PLUM)
        else:
            c.poly(((x,base-h),(x+3,base-1),(x-3,base-1)),body)
            if body==DARK:c.line(x-1,base-h+3,x-2,base-2,GRASS)
    else:
        c.ellipse(x,base-h+2,3,2,body)
        c.ellipse(x-2,base-h+3,2,2,body)
        if body==DARK:c.line(x-2,base-h+1,x,base-h,GRASS)


def panorama(profile):
    """1 KiB cyclorama. Rows 0..5 sky, 6..15 land: two parallax planes."""
    c=Canvas(128,16,NIGHT);rng=random.Random(profile['seed'])
    kind=profile['landmark'];tree=profile['tree'];key=profile['id']
    coastal=kind in ('ocean','coast','cliffs','islands','lagoon','rock','lighthouse','headland')
    sunset=kind in ('ocean','lagoon','lighthouse','dunes','headland')
    # A halftone lower sky creates an extra apparent shade with no palette slot.
    for y in (4,5):
        for x in range(128):
            if (x+y)%4==0:c.pixel(x,y,PLUM)
    if sunset:
        sx=22+profile['seed']%38
        c.ellipse(sx,3,3,3,PEACH);c.ellipse(sx,3,2,2,GOLD)
        c.rect(sx-3,5,6,1,PLUM)
    for x,y,w in ((7+rng.randrange(10),2,16),(70+rng.randrange(12),3,21),(111,2,13)):
        _cloud(c,x,y,w)
    # Muted distant land; near banks receive a restrained rim of light.
    for x in range(128):
        distant=10+round(1.4*math.sin(x*.075+profile['seed']))
        c.rect(x,distant,1,16-distant,PLUM)
        if not coastal:
            near=14+round(1.8*math.sin(x*.048+profile['seed']*.2))
            c.rect(x,near,1,16-near,DARK)
            if x%7<3 and near<15:c.pixel(x,near,GRASS)
    if kind in ('mountain','ridge'):
        for x,y,w in ((15,8,22),(46,6,25),(88,7,27),(119,9,20)):
            c.poly(((x-w,13),(x-3,y+2),(x,y),(x+4,y+1),(x+w,13)),PLUM)
            c.poly(((x-w,13),(x-3,y+2),(x,y),(x-7,11)),CHROME)
            c.poly(((x-6,11),(x,y),(x+4,y+1),(x+12,12)),NIGHT)
        for x in range(128):
            y=13+round(math.sin(x*.07))
            c.rect(x,y,1,16-y,DARK)
            if x%11<4:c.pixel(x,y,GRASS)
    if coastal:
        c.rect(0,11,128,5,VIOLET)
        for x,y,w in ((3,12,9),(24,14,13),(49,12,7),(67,15,18),(94,13,10),(116,15,12)):
            c.rect(x,y,w,1,AQUA)
        # Reflections belong to the water plane; the sun stays in the sky plane.
        if sunset:
            for y,w in ((11,3),(12,5),(14,8)):c.rect(sx-w//2+(y&1),y,w,1,PEACH)
        if kind in ('islands','coast','ocean'):
            c.poly(((0,12),(4,9),(11,8),(19,10),(31,12)),PLUM)
            c.line(4,9,11,8,GRASS)
            c.poly(((95,12),(102,10),(108,10),(117,8),(127,11),(128,12)),DARK)
            c.line(108,10,116,9,GRASS)
        if kind in ('cliffs','headland','lighthouse'):
            c.poly(((0,16),(0,10),(7,9),(15,9),(21,11),(28,12),(34,16)),PLUM)
            c.poly(((0,10),(7,8),(15,8),(23,11),(28,12),(18,12),(9,10)),DARK)
            c.line(1,9,7,8,LIGHT);c.line(8,8,14,8,GRASS)
            c.line(6,11,9,14,CHROME);c.line(14,12,15,14,ORANGE)
            c.line(25,15,33,15,AQUA)
        if kind=='lagoon':
            c.poly(((0,16),(0,11),(12,10),(29,13),(46,16)),PEACH)
            c.poly(((0,13),(10,12),(25,14),(29,16),(0,16)),DARK)
            c.line(23,13,37,15,AQUA)
    if kind in ('forest','pines','ridge','garden','estate','village','heath'):
        for x,h in ((3,4),(15,5),(21,4),(40,6),(46,4),(64,5),(92,5),(101,4),(119,6)):
            _horizon_tree(c,x,14,h,tree,PLUM)
        for x,h in ((8,5),(29,7),(35,4),(58,6),(83,4),(110,7),(122,4)):
            _horizon_tree(c,x,16,h,tree)
    if kind in ('heath','dunes'):
        for x,y,rx in ((9,16,17),(47,17,25),(91,16,20),(125,17,15)):
            c.ellipse(x,y,rx,3,DARK);c.ellipse(x-3,y-1,rx-4,1,GRASS)
        for x in (13,37,62,106):c.line(x,15,x-1,13,ORANGE);c.pixel(x+1,14,GRASS)
    # Miniature architecture has light faces, roof/eave separation and windows.
    if kind in ('town','village','estate','city'):
        if kind=='city':
            for x,w,h in ((73,4,5),(79,6,7),(87,4,8),(93,7,6),(102,4,7),(111,5,5)):
                c.rect(x,15-h,w,h,PLUM);c.rect(x,15-h,2,h,CHROME)
                c.line(x,14-h,x+w-1,14-h,ORANGE)
                for y in range(17-h,14,3):c.pixel(x+w-1,y,PEACH)
        elif kind=='estate' or key=='oakmont':
            c.rect(74,9,28,6,CHROME);c.rect(94,9,8,6,PLUM)
            c.poly(((71,9),(76,6),(98,6),(105,9)),PLUM);c.line(77,6,96,6,ORANGE)
            c.rect(80,10,10,1,PEACH)
            for x in (78,82,86,90):c.rect(x,12,1,3,PEACH)
            for x in (75,93,99):c.rect(x,11,2,2,NIGHT)
            c.rect(82,6,2,2,PLUM)
        else:
            for x,w,h in ((68,8,4),(77,9,5),(88,7,4),(97,10,6),(111,7,4)):
                c.rect(x,14-h,w,h,CHROME);c.rect(x+w-2,14-h,2,h,PLUM)
                c.poly(((x-1,14-h),(x+2,12-h),(x+w-2,12-h),(x+w,14-h)),PLUM)
                c.line(x+2,12-h,x+w-3,12-h,ORANGE)
                c.pixel(x+2,16-h,NIGHT);c.pixel(x+5,16-h,NIGHT)
            if kind=='town':
                c.rect(91,9,3,5,CHROME);c.poly(((90,9),(92,6),(95,9)),PLUM)
                c.pixel(92,10,NIGHT)
    if kind=='lighthouse':
        c.poly(((79,14),(83,11),(101,10),(113,14)),DARK)
        c.poly(((91,13),(92,8),(95,8),(96,13)),CHROME)
        c.line(92,9,92,12,PEACH);c.line(95,9,95,12,PLUM)
        c.rect(91,7,5,2,PLUM);c.rect(92,7,3,1,GOLD)
        c.rect(92,6,3,1,CHROME);c.pixel(93,11,NIGHT)
        c.rect(97,11,6,3,CHROME);c.line(96,10,102,10,ORANGE)
    if kind=='windmill':
        c.poly(((91,15),(93,9),(97,9),(100,15)),CHROME)
        c.poly(((95,9),(97,9),(100,15),(96,15)),PLUM)
        c.line(90,7,99,14,PEACH);c.line(90,14,99,7,PEACH)
        c.line(89,7,91,7,CHROME);c.line(99,6,99,8,CHROME)
        c.line(89,14,91,14,CHROME);c.line(99,13,99,15,CHROME)
        c.pixel(94,10,ORANGE);c.rect(94,13,2,3,NIGHT)
    if kind=='rock':
        c.poly(((78,12),(83,9),(86,6),(92,6),(96,8),(101,12)),CHROME)
        c.poly(((90,7),(92,6),(96,8),(101,12),(92,11)),PLUM)
        c.line(86,6,91,6,PEACH);c.line(82,12,98,12,AQUA)
        c.pixel(86,9,NIGHT);c.rect(87,8,2,1,WHITE)
    if kind=='garden':
        c.line(66,13,86,13,CHROME);c.line(70,12,83,12,PEACH)
        for x in (69,74,80,84):c.pixel(x,14,PLUM)
        for x in (10,15,21,93,99,117):c.rect(x,14,3,2,HOT);c.pixel(x,13,PEACH)
    if kind in ('coast','rock','town'):
        c.rect(3,15,28,1,PLUM)
        for x in range(4,29,5):c.rect(x,14,3,1,CHROME)
    if kind in ('forest','heath'):
        for x in (16,51,98):c.rect(x,15,3,1,HOT if tree=='heather' else PEACH)
    return c


def build_course_art(courses):
    from sd_art import build_art
    art=build_art()
    art['skies']=[panorama(PROFILES[c['id']]).packed() for c in courses]
    art['scenery']=[b''.join(tree_sprite(PROFILES[c['id']],v).packed() for v in (0,1)) for c in courses]
    return art
