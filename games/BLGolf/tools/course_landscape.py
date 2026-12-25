"""Desktop landscape editing: quiet silhouettes, mown ribbons, framing groves.

The source route, active green and principal hazards anchor each composition.
Small neighboring fragments deliberately give way to handheld readability.
"""
import math
import random


def compose(features, route, bounds, green_id, art):
    from shapely.geometry import Point, Polygon, box
    from shapely.ops import unary_union
    from real_courses import polygon_parts
    crop = route.buffer(art['context'], quad_segs=4).intersection(bounds)
    groups = {}
    for material, geometry, fid in features:
        if material == 'woods' or material == 'green' and fid != green_id:
            continue
        # Adjacent fairways should not compete with this hole's landing lane.
        if material == 'fairway':
            geometry = unary_union([p for p in polygon_parts(geometry)
                                    if p.distance(route) < 13])
        clip = bounds if material == 'water' or fid == green_id else crop
        geometry = geometry.intersection(clip)
        minimum = art['bunker_min'] if material == 'sand' else 18
        parts = [p for p in polygon_parts(geometry) if p.area >= minimum]
        if not parts:
            continue
        amount = art['rounding'] if material == 'fairway' else art['bunker_round'] if material == 'sand' else 1.5
        # Closing bridges tiny GIS notches; opening removes needle-like tips.
        shape = unary_union(parts).buffer(amount, quad_segs=3).buffer(-amount, quad_segs=3)
        shape = shape.buffer(-amount*.4, quad_segs=3).buffer(amount*.4, quad_segs=3)
        if material == 'fairway':
            shape = shape.buffer(1.8, quad_segs=3)
        groups.setdefault(material, []).append(shape)
    result = {m: unary_union(g) for m,g in groups.items()}
    # One readable start pad, not every tee-box strip in the source cluster.
    result['tee'] = box(-4.5,-3.5,4.5,3.5).buffer(1,quad_segs=2)
    green = result['green']
    # The real tee often sits 100 m from mapped fairway. On 128 pixels that
    # becomes an empty rough-colored foreground. An illustrated mown approach
    # makes the route legible from the ball; real sand and water paint over it.
    left,right=[],[]
    steps=max(8,math.ceil(route.length/22))
    for i in range(steps+1):
        distance=route.length*i/steps
        p=route.interpolate(distance)
        a=route.interpolate(max(0,distance-1));b=route.interpolate(min(route.length,distance+1))
        dx,dy=b.x-a.x,b.y-a.y; length=math.hypot(dx,dy) or 1
        width=13+3*math.sin(i*math.pi/steps)+2*math.sin(i*.85)
        left.append((p.x+dy/length*width,p.y-dx/length*width))
        right.append((p.x-dy/length*width,p.y+dx/length*width))
    ribbon=Polygon(left+right[::-1]).buffer(0).buffer(4,quad_segs=3)
    # A broad approach collar separates the putting surface from the rough.
    result['fairway'] = unary_union([result.get('fairway', Point().buffer(0)),
                                     ribbon, green.buffer(art['fringe'], quad_segs=4)])
    return result


def mowing(fairway, bounds, spacing):
    from shapely.geometry import Polygon
    from real_courses import polygon_parts
    x0,y0,x1,y1 = bounds.bounds
    # One continuous gentle diagonal: no alternating screen-space styles.
    skew = .25
    start = math.floor((y0-skew*x1)/spacing/2)*spacing*2
    for y in range(0, math.ceil((y1-skew*x0-start)/(spacing*2))+1):
        at = start+y*spacing*2
        band = Polygon(((x0,at+skew*x0),(x1,at+skew*x1),
                        (x1,at+spacing+skew*x1),(x0,at+spacing+skew*x0)))
        for p in polygon_parts(fairway.intersection(band)):
            if p.area>25:
                yield p


def frame_trees(route, bounds, encoded_material, art, profile, seed):
    """Authored clumps follow each route, with open landing and cup sightlines."""
    rng = random.Random(seed)
    small = profile['tree'] in ('scrub','gorse','heather')
    trees=[]
    # Alternate clusters, not a row of equally spaced lollipops. Near-tee
    # framing receives first choice, then the dogleg and green surroundings.
    anchors = [.07,.22,.48,.74,.94]
    for i in range(180):
        t = anchors[(i//4)%len(anchors)] + rng.uniform(-.065,.065)
        distance = max(0,min(route.length,route.length*t))
        p=route.interpolate(distance)
        a=route.interpolate(max(0,distance-1));b=route.interpolate(min(route.length,distance+1))
        dx,dy=b.x-a.x,b.y-a.y; length=math.hypot(dx,dy) or 1
        side=art['side'] * (-1 if (i//4)%2 else 1)
        lateral=rng.uniform(23,art['context']+12)
        x,y=p.x+dy/length*lateral*side,p.y-dx/length*lateral*side
        from shapely.geometry import Point
        if not bounds.buffer(-4).contains(Point(x,y)):
            continue
        xd,yd=round(x*10),round(y*10)
        # Integer point-in-polygon rounds an edge intersection by <1 dm.
        # Keep the trunk off that boundary in both desktop and device math.
        if any(encoded_material(xd+ox,yd+oy) != 'rough'
               for ox,oy in ((0,0),(-5,0),(5,0),(0,-5),(0,5))):
            continue
        if any((xd-tx)**2+(yd-ty)**2<90**2 for tx,ty,_,_ in trees):
            continue
        height=rng.randrange(55,100) if small else rng.randrange(145,231)
        radius=rng.randrange(26,47) if small else rng.randrange(44,76)
        trees.append((xd,yd,height,radius))
        if len(trees)>=art['grove']:
            break
    return trees
