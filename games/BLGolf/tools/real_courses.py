"""Compile the supplied Golf World 25 source evidence into local course data.

The original GeoPackage and archives are never modified. This desktop stage
preserves one projected coordinate frame per course, source identities, source
quality notes, and polygon interior rings. It does not claim current cups or
verified named-tee positions. Runtime packing is a separate bounded stage.

Optional desktop dependencies: shapely, pyproj, rasterio, numpy. A project-local
installation in out/golf-course-tools is recognized without changing Python.
"""
from __future__ import annotations

import argparse
from collections import Counter
import gzip
import hashlib
import json
import math
from pathlib import Path
import sqlite3
import struct
import sys
import zipfile

GAME = Path(__file__).resolve().parents[1]
ROOT = GAME.parents[1]
DEFAULT_SOURCE = ROOT / "out" / "golf-course-data"
DEFAULT_OUT = ROOT / "out" / "golf-real-courses"
BAKED = GAME / "content" / "courses"
LOCAL_DEPS = ROOT / "out" / "golf-course-tools"
if LOCAL_DEPS.is_dir():
    sys.path.insert(0, str(LOCAL_DEPS))

# Explicit selections are reproducible; never infer a tee colour from geometry
# or combine published rows from different cards. Context is retained below.
SCORECARDS = {
    "pine_valley": "pine_valley_championship",
    "cypress_point": "cypress_point_2025_walker_cup",
    "st_andrews_old": "st_andrews_old_2022_open_championship",
    "royal_county_down": "royal_county_down_blue",
    "shinnecock_hills": "shinnecock_hills_2026_u_s_open",
    "national_golf_links": "national_golf_links_white",
    "royal_melbourne_west": "royal_melbourne_west_blue_men",
    "augusta_national": "augusta_national_2026_masters",
    "oakmont": "oakmont_official_course_tour",
    "sand_hills": "sand_hills_back",
    "muirfield": "muirfield_white",
    "royal_dornoch": "royal_dornoch_white_gents",
    "merion_east": "merion_east_2022_curtis_cup",
    "royal_portrush": "royal_portrush_navy",
    "pebble_beach": "pebble_beach_blue",
    "fishers_island": "fishers_island_blue",
    "chicago_golf_club": "chicago_golf_club_white",
    "turnberry_ailsa": "turnberry_ailsa_white",
    "tara_iti": "tara_iti_championship_18birdies",
    "pinehurst_no2": "pinehurst_no2_blue",
    "los_angeles_north": "los_angeles_north_2023_u_s_open_official_fact_sheet",
    "sunningdale_old": "sunningdale_old_2024_curtis_cup",
    "friars_head": "friars_head_members",
    "kingston_heath": "kingston_heath_white",
    "north_berwick_west": "north_berwick_west_white",
}

MATERIALS = {
    "golf:fairway": "fairway", "golf:green": "green", "golf:tee": "tee",
    "golf:bunker": "sand", "natural:sand": "sand", "natural:beach": "sand",
    "natural:water": "water", "golf:water_hazard": "water",
    "golf:lateral_water_hazard": "water", "natural:wood": "woods",
    "landuse:forest": "woods", "natural:scrub": "woods", "golf:rough": "rough",
}
MATERIAL_IDS = {"tee": 0, "fairway": 1, "rough": 2, "sand": 3,
                "water": 4, "woods": 5, "green": 6}
SHORT_NAMES = {
    "royal_county_down": "ROYAL COUNTY DN", "shinnecock_hills": "SHINNECOCK",
    "national_golf_links": "NATL GOLF LINKS", "royal_melbourne_west": "ROYAL MELBOURNE",
    "augusta_national": "AUGUSTA", "los_angeles_north": "LOS ANGELES N",
    "north_berwick_west": "NORTH BERWICK", "chicago_golf_club": "CHICAGO GC",
}
SKY_IDS = dict(pine_valley=2,cypress_point=1,st_andrews_old=1,royal_county_down=1,
    shinnecock_hills=3,national_golf_links=1,royal_melbourne_west=3,augusta_national=2,
    oakmont=0,sand_hills=3,muirfield=1,royal_dornoch=1,merion_east=0,royal_portrush=1,
    pebble_beach=1,fishers_island=1,chicago_golf_club=0,turnberry_ailsa=1,tara_iti=3,
    pinehurst_no2=2,los_angeles_north=0,sunningdale_old=2,friars_head=3,kingston_heath=3,
    north_berwick_west=1)


def sha256(path):
    digest = hashlib.sha256()
    with Path(path).open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


class Source:
    def __init__(self, root=DEFAULT_SOURCE):
        self.root = Path(root)
        self.database = self.root / "golf_world25.gpkg"
        self.db = sqlite3.connect(self.database.resolve().as_uri() + "?mode=ro", uri=True)
        self.db.row_factory = sqlite3.Row
        self.zip = zipfile.ZipFile(self.root / "golf_world25_database_terrain.zip")

    def rows(self, sql, values=()):
        return [dict(row) for row in self.db.execute(sql, values)]

    def geojson(self, course_id, name):
        return json.loads(self.zip.read(f"golf_world25/vectors/{course_id}/{name}.geojson"))

    def catalog(self):
        return self.rows("SELECT * FROM coverage ORDER BY rank")

    def extract_asset(self, asset, target=DEFAULT_OUT / "source-assets"):
        """Extract only selected terrain files and verify their supplied digest."""
        relative = Path(asset["relative_path"])
        if relative.is_absolute() or ".." in relative.parts:
            raise ValueError("Unsafe asset path in source metadata")
        destination = Path(target) / relative
        if not destination.exists() or sha256(destination) != asset["sha256"]:
            raw = self.zip.read("golf_world25/" + relative.as_posix())
            if hashlib.sha256(raw).hexdigest() != asset["sha256"]:
                raise ValueError("Source asset checksum mismatch: " + str(relative))
            destination.parent.mkdir(parents=True, exist_ok=True)
            destination.write_bytes(raw)
        return destination


def polygon_parts(geometry):
    if geometry.geom_type == "Polygon":
        return [geometry]
    if geometry.geom_type in ("MultiPolygon", "GeometryCollection"):
        return [polygon for part in geometry.geoms for polygon in polygon_parts(part)]
    return []


def load_course(source, course_id):
    """Return a JSON-compatible source course, using local projected metres.

    All feature geometry retains GeoJSON's rings/type conventions, but these
    local metre coordinates are deliberately not labelled geographic GeoJSON.
    """
    from pyproj import Transformer
    from shapely.geometry import Point, mapping, shape
    from shapely.ops import transform

    meta = source.rows("SELECT * FROM courses WHERE course_id=?", (course_id,))[0]
    coverage = source.rows("SELECT * FROM coverage WHERE course_id=?", (course_id,))[0]
    crs = coverage["local_metric_crs"]
    projection = Transformer.from_crs("EPSG:4326", crs, always_xy=True)
    origin = projection.transform(meta["longitude"], meta["latitude"], errcheck=True)
    origin = [math.floor(v / 100) * 100 for v in origin]

    def local(x, y, z=None):
        ex, ny = projection.transform(x, y, errcheck=True)
        try:
            return ([v-origin[0] for v in ex], [v-origin[1] for v in ny])
        except TypeError:
            return ex-origin[0], ny-origin[1]

    features, geoms = [], {}
    for feature in source.geojson(course_id, "features")["features"]:
        props = feature["properties"]
        geometry = transform(local, shape(feature["geometry"]))
        if geometry.is_empty:
            continue
        fid = props["feature_id"]
        geoms[fid] = geometry
        features.append(dict(id=fid, kind=props["kind"], material=MATERIALS.get(props["kind"]),
            geometry=mapping(geometry), source_id=props["source_id"],
            source_timestamp=props.get("osm_timestamp"),
            source_geometry_repaired=props.get("geometry_repaired", False), tags=props.get("tags", {})))
    boundary_json = source.geojson(course_id, "boundary")
    boundaries = [transform(local, shape(f["geometry"])) for f in boundary_json["features"]]
    bounds = [min(g.bounds[0] for g in boundaries), min(g.bounds[1] for g in boundaries),
              max(g.bounds[2] for g in boundaries), max(g.bounds[3] for g in boundaries)]
    card_id = SCORECARDS[course_id]
    card = source.rows("SELECT * FROM scorecards WHERE scorecard_id=? AND course_id=?", (card_id, course_id))[0]
    scores = source.rows("SELECT * FROM scorecard_holes WHERE scorecard_id=? ORDER BY hole_number", (card_id,))
    if [row["hole_number"] for row in scores] != list(range(1, 19)):
        raise ValueError(f"Incomplete scorecard {card_id}")
    routes = sorted(source.geojson(course_id, "hole_routes")["features"], key=lambda f: f["properties"]["hole_number"])
    if [r["properties"]["hole_number"] for r in routes] != list(range(1, 19)):
        raise ValueError(f"Incomplete routes {course_id}")
    holes = []
    for route, score in zip(routes, scores):
        props = route["properties"]
        number = props["hole_number"]
        geometry = transform(local, shape(route["geometry"]))
        points = [list(p) for p in geometry.coords]
        links = source.rows("SELECT * FROM hole_feature_links WHERE course_id=? AND hole_number=? ORDER BY link_id", (course_id, number))
        greens = [geoms[row["feature_id"]] for row in links if row["role"] == "green"]
        if len(greens) != 1 or not greens[0].covers(Point(points[-1])):
            raise ValueError(f"Missing/ambiguous containing green {course_id}:{number}")
        cup = Point(points[-1])
        # A game-authored stable pin: use the mapped endpoint when comfortably
        # inside the surface; otherwise move inside a safely inset green.
        inset = greens[0].buffer(-2)
        note = "Representative mapped route endpoint; not a current cup."
        if not inset.is_empty and not inset.covers(cup):
            cup = inset.representative_point()
            note = "Game-authored representative pin inside a 2m inset of the mapped green."
        holes.append(dict(number=number, route_xy=points, tee_xy=points[0], cup_xy=[cup.x,cup.y],
            par=score["par"], published_length_m=score["length_m"], route_length_m=geometry.length,
            source_route_id=props["route_id"], source_route_feature_id=props["feature_id"],
            source_card_id=card_id, source_green_id=next(r["feature_id"] for r in links if r["role"] == "green"),
            tee_note="Representative mapped route start; named tee colour is unverified.", cup_note=note,
            route_direction_corrected=props["direction_reversed_from_source"], feature_links=links))
    # Course point geometry is redundant and binary, so retain only its facts.
    meta.pop("geom", None)
    return dict(id=course_id, name=meta["name"], rank=meta["rank"], schema="golf-source-local-v1",
        coordinate_frame=dict(crs=crs, origin_easting_northing_m=origin, axes="x east, y north, metres",
            projection=projection.description), bounds_m=bounds,
        boundary=[mapping(g) for g in boundaries], features=features, holes=holes,
        scorecard=card, coverage=coverage,
        assets=source.rows("SELECT * FROM assets WHERE course_id=? ORDER BY asset_id", (course_id,)),
        quality_issues=source.rows("SELECT * FROM quality_issues WHERE course_id=? ORDER BY issue_id", (course_id,)),
        sources=source.rows("SELECT * FROM sources WHERE course_id=? ORDER BY source_id", (course_id,)),
        source_database_sha256=sha256(source.database))


def inspect_budget(course, margin=80, tolerance=2):
    """Measure truthful polygon complexity before setting a runtime cap."""
    from shapely.geometry import LineString, shape
    stats = []
    relevant = [(f, shape(f["geometry"])) for f in course["features"] if f["material"]]
    for hole in course["holes"]:
        crop = LineString(hole["route_xy"]).buffer(margin)
        counts = Counter()
        vertices, rings, area_error = 0, 0, 0.0
        for f, original in relevant:
            if not original.intersects(crop):
                continue
            geometry = original.intersection(crop)
            simplified = geometry.simplify(tolerance, preserve_topology=True)
            for polygon in polygon_parts(simplified):
                counts[f["material"]] += 1
                all_rings = [polygon.exterior, *polygon.interiors]
                rings += len(all_rings)
                vertices += sum(len(r.coords)-1 for r in all_rings)
            area_error += geometry.symmetric_difference(simplified).area
        stats.append(dict(hole=hole["number"], route_vertices=len(hole["route_xy"]),
            polygons=sum(counts.values()), rings=rings, vertices=vertices,
            vertex_bytes_int16=vertices*4, material_counts=dict(counts),
            symmetric_difference_m2=round(area_error,2)))
    return stats


class HeightSource:
    """Sample the supplied DEM; flagged zero cells stay invalid until filling."""
    def __init__(self, source, course):
        import rasterio
        from pyproj import Transformer
        self.course = course
        self.asset = next(a for a in course["assets"] if a["asset_kind"] == "terrain")
        if self.asset["vertical_unit"] not in ("m", "meter", "meters", "metre", "metres"):
            raise ValueError("DEM must already be in metres: " + self.asset["asset_id"])
        self.file = rasterio.open(source.extract_asset(self.asset))
        self.transform = Transformer.from_crs(course["coordinate_frame"]["crs"], self.file.crs, always_xy=True)
        self.mask = None
        quality = [a for a in course["assets"] if a["asset_kind"] == "quality_mask" and
                   a["parent_asset_id"] == self.asset["asset_id"]]
        if quality:
            self.mask = rasterio.open(source.extract_asset(quality[0]))
            if self.mask.transform != self.file.transform or self.mask.shape != self.file.shape:
                raise ValueError("DEM quality mask does not align")

    def sample(self, positions):
        import numpy as np
        ox, oy = self.course["coordinate_frame"]["origin_easting_northing_m"]
        world = [self.transform.transform(x+ox,y+oy,errcheck=True) for x,y in positions]
        values = []
        flags = list(self.mask.sample(world,masked=True)) if self.mask else [None]*len(world)
        for sample, flag in zip(self.file.sample(world,masked=True),flags):
            good = not np.ma.is_masked(sample[0]) and math.isfinite(float(sample[0]))
            if flag is not None and (np.ma.is_masked(flag[0]) or int(flag[0]) != 0):
                good = False
            values.append(float(sample[0]) if good else None)
        return values

    def close(self):
        self.file.close()
        if self.mask:
            self.mask.close()


def _quantize_polygon(polygon, x0, y0, step_x, step_y):
    """Snap in the exact handheld lattice, repair, and keep genuine interiors."""
    from shapely import make_valid, set_precision
    from shapely.geometry import Polygon
    def ring(coords):
        result = []
        for x,y in coords:
            q = (max(0,min(255,round((x*10-x0)/step_x))),
                 max(0,min(255,round((y*10-y0)/step_y))))
            if not result or q != result[-1]:
                result.append(q)
        if len(result)>1 and result[0]==result[-1]:
            result.pop()
        return result
    outer = ring(polygon.exterior.coords)
    if len(set(outer)) < 3:
        return []
    holes = [r for part in polygon.interiors if len(set(r:=ring(part.coords))) >= 3]
    snapped = set_precision(make_valid(Polygon(outer,holes)),1,mode="valid_output")
    # A second simplify only removes exact collinear points introduced by snap.
    return [p.simplify(0,preserve_topology=True) for p in polygon_parts(snapped) if p.area >= .5]


def compile_hole(course, hole, height_source):
    """Build Course.h's v3 1890-byte payload, padded/checksummed to2048."""
    from shapely.affinity import affine_transform
    from shapely.geometry import LineString, Point, Polygon, box
    from shapely.ops import unary_union, polygonize
    from shapely import make_valid

    tee_x,tee_y = hole["tee_xy"]
    end_x,end_y = hole["route_xy"][-1]
    length = math.hypot(end_x-tee_x,end_y-tee_y)
    fx,fy = (end_x-tee_x)/length,(end_y-tee_y)/length
    rx,ry = fy,-fx
    matrix = [rx,ry,fx,fy,-tee_x*rx-tee_y*ry,-tee_x*fx-tee_y*fy]
    def local(p):
        dx,dy = p[0]-tee_x,p[1]-tee_y
        return (dx*rx+dy*ry,dx*fx+dy*fy)
    def world(p):
        return (tee_x+p[0]*rx+p[1]*fx,tee_y+p[0]*ry+p[1]*fy)
    path = [local(p) for p in hole["route_xy"]]
    route = LineString(path)
    x0 = math.floor((min(p[0] for p in path)-80)*10)
    y0 = math.floor((min(p[1] for p in path)-80)*10)
    step_x = math.ceil(((max(p[0] for p in path)+80)*10-x0)/255)
    step_y = math.ceil(((max(p[1] for p in path)+80)*10-y0)/255)
    bounds = box(x0/10,y0/10,(x0+255*step_x)/10,(y0+255*step_y)/10)
    if not 1 <= step_x <= 64 or not 1 <= step_y <= 64:
        raise ValueError("Hole exceeds runtime world bounds")
    from shapely.geometry import shape
    features = []
    tree_candidates = []
    source_ids = []
    for feature in course["features"]:
        geometry = affine_transform(shape(feature["geometry"]),matrix)
        if not geometry.intersects(bounds):
            continue
        material = feature["material"]
        if feature["kind"] == "natural:tree" and geometry.geom_type == "Point":
            tree_candidates.append((geometry.distance(route),feature["id"],geometry.x,geometry.y))
        if material and material != "rough" and polygon_parts(geometry):
            if material == "tee" and geometry.distance(Point(0,0)) > 15:
                continue
            features.append((material,geometry,feature["id"]))
            source_ids.append(feature["id"])
    active_green = next(g for m,g,fid in features if fid==hole["source_green_id"])

    # Ocean is not encoded as a water polygon in OSM. Partition the complete
    # view by directed coastline edges, then classify each connected face.
    # A wide one-sided buffer is WRONG around concave bays: it floods land.
    # An isolated line that does not partition the view cannot define ocean.
    coast_ids, coast_lines = [], []
    for feature in course["features"]:
        if feature["kind"] != "natural:coastline":
            continue
        geometry = affine_transform(shape(feature["geometry"]),matrix)
        if not geometry.intersects(bounds) or geometry.geom_type not in ("LineString","MultiLineString"):
            continue
        lines = [geometry] if geometry.geom_type=="LineString" else list(geometry.geoms)
        coast_lines.extend(lines)
        coast_ids.append(feature["id"])
    if coast_lines:
        edges = unary_union([bounds.boundary,*[g.intersection(bounds) for g in coast_lines]])
        faces = list(polygonize(edges))
        oceans = []
        if len(faces)>1:
            for face in faces:
                point = face.representative_point()
                line = min(coast_lines,key=lambda g:g.distance(point))
                distance = line.project(point)
                a,b = line.interpolate(max(0,distance-.1)),line.interpolate(min(line.length,distance+.1))
                cross = (b.x-a.x)*(point.y-a.y)-(b.y-a.y)*(point.x-a.x)
                if cross<0 and not face.covers(Point(0,0)) and not face.covers(Point(local(hole["cup_xy"]))):
                    oceans.append(face)
        if oceans:
            features.insert(0,("water",unary_union(oceans),"authored:directed_coastline_faces"))

    from course_direction import direction, PROFILES
    from course_landscape import compose, mowing, frame_trees
    art = direction(course['id'],hole['number'])
    profile = PROFILES[course['id']]
    landscape = compose(features,route,bounds,hole['source_green_id'],art)
    MATERIAL_IDS['mowing'] = 17
    chosen = None
    # Spend the bounded vertex cache on legible outlines and world-space
    # mowing. Thin source fragments are edited on the desktop, never at runtime.
    for margin in (art['context'],):
        for tolerance in (1.5,2.0,3.0,4.0,5.5,7.0):
            polygons = []
            for material in ('fairway','mowing','sand','water','tee','green'):
                if material == 'mowing':
                    parts = mowing(landscape['fairway'],bounds,art['stripe']+tolerance*2)
                else:
                    parts = polygon_parts(landscape.get(material,Polygon()))
                for polygon in parts:
                    tol = min(tolerance,1.5) if material == 'green' else tolerance
                    for q in _quantize_polygon(polygon.simplify(tol,preserve_topology=True),x0,y0,step_x,step_y):
                        polygons.append((material,q))
            tee_q = Point(-x0/step_x,-y0/step_y)
            # A visible, explicitly authored start pad is needed where a
            # mapped tee is absent or lattice rounding moved its edge.
            tee_pad = not any(m=="tee" and p.contains(tee_q) for m,p in polygons)
            if tee_pad:
                pad = box(math.floor(tee_q.x-max(1,45/step_x)),
                          math.floor(tee_q.y-max(1,35/step_y)),
                          math.ceil(tee_q.x+max(1,45/step_x)),
                          math.ceil(tee_q.y+max(1,35/step_y)))
                polygons.append(("tee",pad))
            nr = sum(1+len(p.interiors) for _,p in polygons)
            nv = sum(len(p.exterior.coords)-1+sum(len(r.coords)-1 for r in p.interiors) for _,p in polygons)
            max_ring = max((len(r.coords)-1 for _,p in polygons for r in [p.exterior,*p.interiors]),default=0)
            if nr<=63 and nv<=432 and max_ring<=255:
                chosen = (margin,tolerance,polygons,nr,nv,tee_pad)
                break
        if chosen:
            break
    if not chosen:
        raise ValueError(f"Cannot fit illustrated geometry for {course['id']}:{hole['number']}")
    margin,tolerance,polygons,nr,nv,tee_pad = chosen
    cup_x,cup_y = local(hole["cup_xy"])
    cup_q = Point((cup_x*10-x0)/step_x,(cup_y*10-y0)/step_y)
    # Verify the actual encoded green, rather than just its source outline.
    greens = [p for m,p in polygons if m=="green"]
    encoded_green = min(greens,key=lambda p:p.distance(cup_q))
    cup_moved = not encoded_green.covers(cup_q)
    if cup_moved:
        inside = encoded_green.buffer(-.7)
        cup_q = (inside if not inside.is_empty else encoded_green).representative_point()
        cup_x,cup_y = (x0+cup_q.x*step_x)/10,(y0+cup_q.y*step_y)/10
    gr = math.ceil(max(math.hypot((x-cup_q.x)*step_x,(y-cup_q.y)*step_y)
                       for x,y in encoded_green.exterior.coords))
    gr = max(50,min(gr,1000))

    # Map actual elevation into a small 9x9 field. Unknown coastline/flagged
    # zero cells use nearest valid samples, with counts and flags retained.
    sample_xy = [((x0+gx*255*step_x/8)/10,(y0+gy*255*step_y/8)/10)
                 for gy in range(9) for gx in range(9)]
    all_xy = sample_xy+[(0,0),(cup_x,cup_y)]
    heights = height_source.sample([world(p) for p in all_xy])
    reference = heights[81]
    if reference is None or heights[82] is None:
        raise ValueError(f"Invalid authored tee/cup terrain {course['id']}:{hole['number']}")
    valid = [(p,z) for p,z in zip(all_xy,heights) if z is not None]
    unknown = sum(z is None for z in heights[:81])
    for i in range(81):
        if heights[i] is None:
            x,y = all_xy[i]
            heights[i] = min(valid,key=lambda a:(a[0][0]-x)**2+(a[0][1]-y)**2)[1]
    dm = [round((z-reference)*10*art['relief']) for z in heights[:81]]
    height_base = min(dm)
    height_step = max(1,math.ceil((max(dm)-height_base)/255))
    if height_step>255 or not -32768<=height_base<=32767:
        raise ValueError("Unencodable height range")
    elevations = [max(0,min(255,round((z-height_base)/height_step))) for z in dm]
    slope_z = height_source.sample([world((cup_x-3,cup_y)),world((cup_x+3,cup_y)),
                                    world((cup_x,cup_y-3)),world((cup_x,cup_y+3))])
    slope = [0,0]
    if all(z is not None for z in slope_z):
        # Match the existing roll engine's bounded arcade slope acceleration.
        slope = [round(-(slope_z[1]-slope_z[0])/6*256),round(-(slope_z[3]-slope_z[2])/6*256)]
        magnitude = math.hypot(*slope)
        if magnitude>36:
            slope = [round(v*36/magnitude) for v in slope]
    def encoded_material(x_dm,y_dm):
        point = Point((x_dm-x0)/step_x,(y_dm-y0)/step_y)
        material = "rough"
        for mat,polygon in polygons:
            if mat != "mowing" and polygon.contains(point):
                material = mat
        return material
    trees = frame_trees(route,bounds,encoded_material,art,profile,
                        profile['seed']+hole['number']*917)

    # One explicitly typed point cloud uses the same vertex cache. These
    # grass clumps have no collision surface and are painted before fairways.
    import random
    rng=random.Random(profile['seed']+hole['number']*137)
    tufts=[]
    for i in range(700):
        q=(rng.randrange(12,244),rng.randrange(12,244))
        if q not in tufts and encoded_material(x0+q[0]*step_x,y0+q[1]*step_y)=='rough':
            tufts.append(q)
        if len(tufts)==80:break
    nr+=1;nv+=len(tufts)

    path_dm = [(round(x*10),round(y*10)) for x,y in path]
    segments = [math.isqrt((b[0]-a[0])**2+(b[1]-a[1])**2) for a,b in zip(path_dm,path_dm[1:])]
    if len(path_dm)>8 or any(s<1 for s in segments):
        raise ValueError("Invalid exact route")
    flags = int(unknown>0) | int(bool(coast_ids))*2 | int(cup_moved)*4 | int(margin<80)*8
    out = bytearray(2048)
    struct.pack_into("<8BH4h",out,0,hole["number"]-1,hole["par"],len(path_dm),len(trees),
        nr,height_step,flags,0,nv,x0,y0,step_x,step_y)
    struct.pack_into("<8h",out,18,*([p[0] for p in path_dm]+[0]*(8-len(path_dm))))
    struct.pack_into("<8h",out,34,*([p[1] for p in path_dm]+[0]*(8-len(path_dm))))
    struct.pack_into("<7h",out,50,*(segments+[0]*(7-len(segments))))
    struct.pack_into("<4hbbHBBh",out,64,sum(segments),gr,round(cup_x*10),round(cup_y*10),
        *slope,0,0,0,height_base)
    out[80:161] = bytes(elevations)
    for i,tree in enumerate(trees):
        struct.pack_into("<hhBB",out,162+i*6,*tree)
    ri=1;vi=len(tufts)
    xs,ys=zip(*tufts)
    struct.pack_into('<H6B',out,354,0,len(tufts),18,min(xs),min(ys),max(xs),max(ys))
    for i,point in enumerate(tufts):struct.pack_into('<BB',out,866+i*2,*point)
    encoded_features = [dict(material='tufts',kind='point_cloud',rings=[tufts])]
    for material,polygon in polygons:
        record = dict(material=material,rings=[])
        for interior,ring in enumerate([polygon.exterior,*polygon.interiors]):
            points = [(round(x),round(y)) for x,y in list(ring.coords)[:-1]]
            xs,ys = zip(*points)
            struct.pack_into("<H6B",out,354+ri*8,vi,len(points),MATERIAL_IDS[material] | (128 if interior else 0),
                             min(xs),min(ys),max(xs),max(ys))
            for point in points:
                struct.pack_into("<BB",out,866+vi*2,*point)
                vi += 1
            ri += 1
            record["rings"].append(points)
        encoded_features.append(record)
    assert ri==nr and vi==nv
    checksum = 2166136261
    for value in out[:1890]:
        checksum = ((checksum ^ value)*16777619)&0xFFFFFFFF
    struct.pack_into("<I",out,2044,checksum)
    report = dict(number=hole["number"],vertices=nv,rings=nr,context_margin_m=margin,
        simplify_tolerance_m=tolerance,quantization_dm=[step_x,step_y],
        bbox_dm=[x0,y0,x0+255*step_x,y0+255*step_y],features=encoded_features,
        source_feature_ids=source_ids,coastline_source_ids=coast_ids,
        inverse_transform=dict(tee_xy=hole["tee_xy"],right=[rx,ry],forward=[fx,fy]),
        terrain_reference_elevation_m=reference,terrain_source=height_source.asset["asset_id"],
        missing_height_samples_filled=unknown,height_quantization_dm=height_step,
        cup_moved_after_quantization=cup_moved,game_cup_dm=[round(cup_x*10),round(cup_y*10)],
        authored_tee_pad=tee_pad,art_direction=art,art_profile=profile["title"],
        game_tee_note=hole["tee_note"],game_cup_note=hole["cup_note"],
        tree_points_in_context=len(tree_candidates),tree_representatives=len(trees),
        tree_placement="authored framing groves",
        source_card_id=hole["source_card_id"],published_length_m=hole["published_length_m"],
        actual_route_length_m=sum(segments)/10)
    return bytes(out),report


def rebuild_real_courses(source_root=DEFAULT_SOURCE, out_dir=DEFAULT_OUT):
    """Explicit GIS conversion: writes bounded records and traceable evidence."""
    source = Source(source_root)
    out_dir = Path(out_dir)
    result = []
    index = []
    BAKED.mkdir(parents=True,exist_ok=True)
    (BAKED / "LICENSES_AND_ATTRIBUTION.md").write_bytes(source.zip.read("golf_world25/LICENSES_AND_ATTRIBUTION.md"))
    for row in source.catalog():
        course_id = row["course_id"]
        cached = out_dir / "source" / (course_id+".json.gz")
        course = json.loads(gzip.decompress(cached.read_bytes())) if cached.exists() else load_course(source,course_id)
        heights = HeightSource(source,course)
        try:
            holes,reports = zip(*(compile_hole(course,hole,heights) for hole in course["holes"]))
        finally:
            heights.close()
        # Geographic family selects an art bank; geometry always comes from the
        # real source. Palettes may be changed without touching collision data.
        from course_direction import PROFILES
        sky = len(result)
        name = SHORT_NAMES.get(course_id,course["name"].upper())[:15]
        result.append(dict(id=course_id,name=name,full_name=course["name"],skyId=sky,
            palette=PROFILES[course_id]["palette"],pars=[h["par"] for h in course["holes"]],holes=list(holes)))
        baked_binary = b"".join(holes)
        (BAKED / (course_id+".bin")).write_bytes(baked_binary)
        index.append({k:v for k,v in result[-1].items() if k!="holes"} |
                     dict(file=course_id+".bin",sha256=hashlib.sha256(baked_binary).hexdigest(),
                          source_scorecard=course["scorecard"]["scorecard_id"]))
        target = out_dir / "compiled"
        target.mkdir(parents=True,exist_ok=True)
        (target/(course_id+".bin")).write_bytes(b"".join(holes))
        evidence = dict(id=course_id,name=course["name"],
            scorecard=course["scorecard"],coordinate_frame=course["coordinate_frame"],holes=reports,
            quality_issues=course["quality_issues"],sources=course["sources"],
            source_database_sha256=course["source_database_sha256"])
        (target/(course_id+".json")).write_text(json.dumps(evidence,separators=(",",":")),encoding="utf-8")
        (BAKED/(course_id+".json.gz")).write_bytes(gzip.compress(json.dumps(evidence,separators=(",",":"),ensure_ascii=False).encode(),mtime=0))
        print(f'{course_id}: compiled18 holes; max {max(h["vertices"] for h in reports)} vertices/{max(h["rings"] for h in reports)} rings',flush=True)
    index_tmp = BAKED / "index.json.tmp"
    index_tmp.write_text(json.dumps(dict(format_version=4,hole_bytes=2048,
        source_database_sha256=sha256(source.database),courses=index),indent=2)+"\n",encoding="utf-8")
    index_tmp.replace(BAKED / "index.json")
    return result


def build_real_courses():
    """Fast pack-builder API. Ordinary builds need no GIS modules/source zip."""
    filename = BAKED / "index.json"
    if not filename.exists():
        raise FileNotFoundError("Missing baked courses; run tools/real_courses.py --rebuild")
    index = json.loads(filename.read_text(encoding="utf-8"))
    result = []
    for entry in index["courses"]:
        data = (BAKED / entry["file"]).read_bytes()
        if len(data)!=18*2048 or hashlib.sha256(data).hexdigest()!=entry["sha256"]:
            raise ValueError("Invalid baked course: "+entry["id"])
        result.append({k:v for k,v in entry.items() if k not in ("file","sha256")} |
                      dict(holes=[data[i*2048:(i+1)*2048] for i in range(18)]))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=DEFAULT_SOURCE)
    parser.add_argument("--out", type=Path, default=DEFAULT_OUT)
    parser.add_argument("--course", action="append", help="stable course id; default all25")
    parser.add_argument("--budget", action="store_true", help="measure 2m polygon simplification")
    parser.add_argument("--rebuild", action="store_true", help="write complete v3 runtime hole records")
    args = parser.parse_args()
    source = Source(args.source)
    args.out.mkdir(parents=True,exist_ok=True)
    (args.out / "LICENSES_AND_ATTRIBUTION.md").write_bytes(source.zip.read("golf_world25/LICENSES_AND_ATTRIBUTION.md"))
    report = []
    for row in source.catalog():
        if args.course and row["course_id"] not in args.course:
            continue
        course = load_course(source,row["course_id"])
        raw = json.dumps(course,separators=(",",":"),ensure_ascii=False).encode("utf-8")
        destination = args.out / "source" / (course["id"] + ".json.gz")
        destination.parent.mkdir(parents=True,exist_ok=True)
        destination.write_bytes(gzip.compress(raw,mtime=0))
        entry = dict(id=course["id"],name=course["name"],holes=len(course["holes"]),
            par=sum(h["par"] for h in course["holes"]),scorecard=course["scorecard"]["scorecard_id"],
            mapped_tee_holes=row["holes_with_tee_area_candidates"],
            route_vertices=max(len(h["route_xy"]) for h in course["holes"]),
            terrain_resolution_m=json.loads(row["terrain_resolution_m"]))
        if args.budget:
            entry["polygon_budget"] = inspect_budget(course)
        report.append(entry)
        print(f'{course["id"]}: 18 holes, par {entry["par"]}, {len(course["features"])} source features',flush=True)
    (args.out / "source-report.json").write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
    if args.rebuild:
        rebuild_real_courses(args.source,args.out)


if __name__ == "__main__":
    main()
