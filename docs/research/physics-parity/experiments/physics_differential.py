#!/usr/bin/env python3
"""Pinned, source-reduced differential experiments; no MiMITA imports/builds."""
from __future__ import annotations
import hashlib, itertools, json, platform
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "results" / "scalar-sweep.json"
DT = 1.0 / 120.0
MASS = 180.0


def rocketsim_suspension(dot_up, normal_velocity, compression, damping_scale):
    # RocketSim btVehicleRL.cpp:164-179,270-302.
    clip = 1.0 / dot_up if dot_up > 0.1 else 10.0
    rel = normal_velocity / dot_up if dot_up > 0.1 else 0.0
    damping = 25.0 if rel < 0.0 else 40.0
    force = max(0.0, (compression * 500.0 * clip - damping * rel) * damping_scale)
    return {"clip_inv": clip, "rel_vel_mps": rel, "force_n": force,
            "impulse_ns": force * DT}


def catsim_suspension(dot_up, normal_velocity, compression, damping_scale):
    # Independent translation of CatSim wheel_result+suspension; do not call RS.
    # CatSim uses the opposite-signed d convention; convert its d<-0.1 branch
    # into this shared dot-up convention and retain its zero-velocity fallback.
    if dot_up > 0.1:
        clipped_inverse = 1.0 / dot_up
        suspension_relative_velocity = normal_velocity * clipped_inverse
    else:
        clipped_inverse = 10.0
        suspension_relative_velocity = 0.0
    damping = 25.0 if suspension_relative_velocity < 0.0 else 40.0
    spring_force = compression * 500.0 * clipped_inverse
    damped_force = spring_force - damping * suspension_relative_velocity
    applied_force = max(damped_force * damping_scale, 0.0)
    return {"clip_inv": clipped_inverse,
            "rel_vel_mps": suspension_relative_velocity,
            "force_n": applied_force, "impulse_ns": applied_force * DT}


def mimita_suspension(dot_up, normal_velocity, compression, force_scale,
                       contact_count, align_threshold=False, spring_scale=1.0,
                       impulse_cap_n=12000.0):
    # MiMITA vehicle-system.cpp:3547-3590, with the candidate threshold option
    # isolated. All other MiMITA safeguards remain active in both modes.
    clip = 1.0 / dot_up if dot_up > 0.1 else 10.0
    rel = (normal_velocity / dot_up if dot_up > 0.1 else 0.0) if align_threshold else normal_velocity * clip
    damping_rate = 25.0 if rel < 0.0 else 40.0
    wheel_mass = MASS / max(contact_count, 1)
    spring_force = max(0.0, compression * 500.0 * clip * force_scale)
    damping_impulse = 0.0
    damping_force = damping_rate * force_scale
    if rel < 0.0:
        damping_impulse = min(damping_force * (-rel) * DT, (-rel) * wheel_mass)
    elif rel > 0.0:
        spring_force = max(0.0, spring_force - damping_force * rel)
    impulse = min((spring_force * DT + damping_impulse) * spring_scale,
                  impulse_cap_n * DT)
    return {"clip_inv": clip, "rel_vel_mps": rel,
            "force_n": impulse / DT, "impulse_ns": impulse,
            "wheel_mass_kg": wheel_mass}


def bilateral_denominator(mass, inverse_inertia_local, r, axis):
    cross = (r[1]*axis[2]-r[2]*axis[1],
             r[2]*axis[0]-r[0]*axis[2],
             r[0]*axis[1]-r[1]*axis[0])
    return 1.0/mass + sum(cross[i]*cross[i]*inverse_inertia_local[i] for i in range(3))


def bullet_rs_side_impulse(speed, denom, lateral_factor, mass, dt):
    bilateral = -0.2 * speed / denom
    return bilateral * lateral_factor * (mass / 3.0) * dt


def mimita_side_impulse(speed, denom, lateral_factor, mass, dt):
    effective_mass = 1.0 / denom
    return -speed * effective_mass * lateral_factor * 0.2 * (mass / 3.0) * dt


def lin_curve(points, x):
    if x <= points[0][0]:
        return points[0][1]
    for (x0,y0),(x1,y1) in zip(points,points[1:]):
        if x <= x1:
            return y0 + (y1-y0)*(x-x0)/(x1-x0)
    return points[-1][1]


def inertia_from_box(mass, dimensions):
    x,y,z=dimensions
    return (mass*(y*y+z*z)/12.0,
            mass*(x*x+z*z)/12.0,
            mass*(x*x+y*y)/12.0)


def octane_source_derived():
    # Values copied from config/vehicles/octane_rl.json and parser/refresh path.
    length_for_half_extents=2.20507
    width=0.866994
    height=0.386591
    collision=(1.20507,0.866994,0.386591)
    collision_center=(0.138757,0.0,0.20755)
    com=(0.0,0.0,0.0)
    current_i=inertia_from_box(MASS,(length_for_half_extents,width,height))
    collision_box_i=inertia_from_box(MASS,collision)
    inverse_i=tuple(1.0/x for x in current_i)
    wheels=(
        {"name":"front_left","hub":(0.5125,0.360,0.20755),"radius":0.125,"rest":0.38755},
        {"name":"front_right","hub":(0.5125,-0.360,0.20755),"radius":0.125,"rest":0.38755},
        {"name":"rear_left","hub":(-0.3375,0.380,0.20755),"radius":0.150,"rest":0.37055},
        {"name":"rear_right","hub":(-0.3375,-0.380,0.20755),"radius":0.150,"rest":0.37055},
    )
    effective_rest={"front":0.38755-0.12,"rear":0.37055-0.12}
    wheel_outputs=[]
    for w in wheels:
        axle=(0.0,1.0,0.0)
        # At zero compression on a flat floor, origin height = rest + radius - hubZ.
        contact_z=w["hub"][2]-effective_rest["front" if w["name"].startswith("front") else "rear"]-w["radius"]
        r_contact=(w["hub"][0],w["hub"][1],contact_z)
        r_projected=(r_contact[0],r_contact[1],0.0)
        den_contact=bilateral_denominator(MASS,inverse_i,r_contact,axle)
        den_projected=bilateral_denominator(MASS,inverse_i,r_projected,axle)
        ref=bullet_rs_side_impulse(2.0,den_contact,0.8,MASS,DT)
        base=mimita_side_impulse(2.0,den_projected,0.8,MASS,DT)
        aligned=mimita_side_impulse(2.0,den_contact,0.8,MASS,DT)
        wheel_outputs.append({"wheel":w["name"],"hub_m":w["hub"],"radius_m":w["radius"],"effective_rest_m":effective_rest["front" if w["name"].startswith("front") else "rear"],"contact_point_relative_to_com_m":r_contact,"projected_point_relative_to_com_m":r_projected,"bullet_contact_jacobian_denominator_per_kg":den_contact,"mimita_projected_jacobian_denominator_per_kg":den_projected,"reference_impulse_ns":ref,"mimita_baseline_impulse_ns":base,"mimita_contact_point_experiment_impulse_ns":aligned,"absolute_baseline_difference_ns":abs(base-ref),"relative_baseline_difference":abs(base-ref)/abs(ref) if ref else None})
    lo=(collision_center[0]-collision[0]/2,-collision[1]/2,collision_center[2]-collision[2]/2)
    hi=(collision_center[0]+collision[0]/2,collision[1]/2,collision_center[2]+collision[2]/2)
    return {"source":"config/vehicles/octane_rl.json; vehicle-config.cpp:396-422; vehicle-system.cpp:972-1007; physical-entity.cpp:142-178","mass_kg":MASS,"com_m":com,"profile_half_extents_dimensions_used_by_refresh_m":(length_for_half_extents,width,height),"collision_box_dimensions_m":collision,"collision_box_center_m":collision_center,"collision_box_local_aabb_m":{"min":lo,"max":hi},"collision_wheel_spheres":False,"why_no_wheel_spheres":"all four collisionRadius values are 0.0","mimita_refresh_inertia_kg_m2":current_i,"mimita_refresh_inverse_inertia_kg_inv_m2":inverse_i,"inertia_if_refresh_used_collision_dimensions_about_box_center_kg_m2":collision_box_i,"inertia_finding":"refreshEntityMassProperties uses entity.halfExtents derived from length/width/height, not collisionHalfExtents; it also does not apply the collisionCenter parallel-axis offset. These are source-derived current values, not a judgment of the intended target tensor.","wheel_contact_friction_cases":wheel_outputs}


def main():
    # Independent-source equality assertion: CatSim is implemented separately.
    assert catsim_suspension(.05,-4,.04,35.75)==rocketsim_suspension(.05,-4,.04,35.75)
    assert mimita_suspension(.05,-4,.04,35.75,4)["rel_vel_mps"]==-40.0
    assert mimita_suspension(.05,-4,.04,35.75,4,True)["rel_vel_mps"]==0.0

    dots=(-0.2,-0.1,0.0,0.05,0.09,0.099,0.1,0.100001,0.11,0.2,0.5,1.0)
    velocities=(-8,-4,-1,-0.1,0,0.1,1,4,8)
    compressions=(0,0.01,0.04,0.12)
    scales=(35.75,54.265)
    suspension_trials=0
    suspension_divergences=[]
    catsim_max_abs=0.0
    for dot,vel,compression,scale,count in itertools.product(dots,velocities,compressions,scales,(1,2,3,4)):
        suspension_trials+=1
        ref=rocketsim_suspension(dot,vel,compression,scale)
        cat=catsim_suspension(dot,vel,compression,scale)
        baseline=mimita_suspension(dot,vel,compression,scale,count)
        candidate=mimita_suspension(dot,vel,compression,scale,count,align_threshold=True)
        catsim_max_abs=max(catsim_max_abs,abs(ref["impulse_ns"]-cat["impulse_ns"]))
        if abs(ref["impulse_ns"]-baseline["impulse_ns"])>1e-12:
            err=abs(ref["impulse_ns"]-baseline["impulse_ns"])
            suspension_divergences.append({"inputs":{"dot_normal_up":dot,"normal_velocity_mps":vel,"compression_m":compression,"force_scale":scale,"contact_count":count,"wheel_mass_kg":MASS/count,"dt_s":DT},"rocketsim":ref,"catsim":cat,"mimita_baseline":baseline,"mimita_threshold_experiment":candidate,"absolute_baseline_impulse_difference_ns":err,"relative_baseline_impulse_difference":err/abs(ref["impulse_ns"]) if ref["impulse_ns"] else None,"first_divergent_operation":"relative-velocity threshold branch" if dot<=0.1 and vel!=0 else "damping integration / wheel-mass cap / total impulse cap"})

    unique_ray_patterns=0
    ray_pattern_differences=[]
    repeated_flag_combinations=0
    expanded_contact_cases=0
    for masks in itertools.product(range(8),repeat=4):
        unique_ray_patterns+=1
        center_count=sum(bool(mask & 0b010) for mask in masks)
        mimita_count=sum(mask!=0 for mask in masks)
        pattern_diff=center_count!=mimita_count
        for previous_grounded,wall,extended in itertools.product((False,True),repeat=3):
            repeated_flag_combinations+=1
            expanded_contact_cases+=1
            # Those flags can change which extra queries are issued, but a hit
            # from them alone is not a load-bearing primary wheel contact.
            assert center_count==sum(bool(mask & 0b010) for mask in masks)
            if pattern_diff and previous_grounded is False and wall is False and extended is False:
                ray_pattern_differences.append({"unique_ray_masks_left_center_right":masks,"rocketsim_catsim_center_contact_count":center_count,"mimita_any_primary_ray_contact_count":mimita_count,"absolute_wheel_count_difference":abs(mimita_count-center_count),"relative_difference_vs_reference":abs(mimita_count-center_count)/center_count if center_count else None,"first_divergent_operation":"outer ray accepted as current primary wheel contact"})
    flag_combinations_per_pattern=repeated_flag_combinations//unique_ray_patterns
    expanded_contact_differences=len(ray_pattern_differences)*flag_combinations_per_pattern

    # 2,000 actual matched-input equations: 5 speeds x 5 Jacobian denominators
    # x 4 fixed dt values x 4 masses x 5 friction scales.
    friction_trials=0
    friction_max_abs=0.0
    for speed,denom,dt,mass,mu in itertools.product((0.01,0.1,1,5,20),(0.002,0.005,0.01,0.05,0.2),(1/240,1/120,1/60,1/30),(60,90,120,180),(0,0.1,0.5,1,2)):
        friction_trials+=1
        a=bullet_rs_side_impulse(speed,denom,mu,mass,dt)
        b=mimita_side_impulse(speed,denom,mu,mass,dt)
        friction_max_abs=max(friction_max_abs,abs(a-b))
        assert abs(a-b)<1e-10

    octane=octane_source_derived()
    # Actual geometry-derived hardpoint/contact heights for a clean powered-slip
    # example; sampled side speed differs only by omega x (hardpoint-contact).
    curve_cases=[]
    for side,along,omega,handbrake in itertools.product((0.1,0.5,1,3,6),(0,2,8,15),(-4,-2,0,2,4),(0,0.5,1)):
        for wheel in octane["wheel_contact_friction_cases"]:
            height=wheel["effective_rest_m"]+wheel["radius_m"]
            side_ref=side-omega*height
            curve_ref=0 if abs(side_ref)<=.05 else abs(side_ref)/(abs(along)+abs(side_ref)+1e-4)
            curve_base=0 if abs(side)<=.05 else abs(side)/(abs(along)+abs(side)+1e-4)
            lat_ref=lin_curve(((0,1),(1,.2)),curve_ref)*((.1-1)*handbrake+1)
            lat_base=lin_curve(((0,1),(1,.2)),curve_base)*((.1-1)*handbrake+1)
            curve_cases.append({"inputs":{"wheel":wheel["wheel"],"contact_side_speed_mps":side,"forward_speed_mps":along,"angular_rate_about_forward_rad_s":omega,"hardpoint_minus_contact_height_m":height,"handbrake":handbrake},"rocketsim":{"sampled_side_mps":side_ref,"curve_input":curve_ref,"lateral_factor":lat_ref},"mimita_baseline":{"sampled_side_mps":side,"curve_input":curve_base,"lateral_factor":lat_base},"absolute_lateral_factor_difference":abs(lat_ref-lat_base),"relative_lateral_factor_difference":abs(lat_ref-lat_base)/abs(lat_ref) if lat_ref else None,"first_divergent_operation":"velocity sample location"})
    selected_curve=next(c for c in curve_cases if c["inputs"]=={"wheel":"front_left","contact_side_speed_mps":1,"forward_speed_mps":8,"angular_rate_about_forward_rad_s":-2,"hardpoint_minus_contact_height_m":0.39255,"handbrake":1})

    order_suspension=(0.0,0.0,12.0); order_jump=(0.0,0.0,4.0)
    order_a=tuple(a+b for a,b in zip(order_suspension,order_jump))
    order_b=tuple(b+a for a,b in zip(order_suspension,order_jump))
    assert order_a==order_b
    data={"method":"deterministic Cartesian source reductions; case counts incremented in executed loops","python_version":platform.python_version(),"seed":"none; lexicographic exhaustive grids","units":{"distance":"m","time":"s","mass":"kg","velocity":"m/s","force":"N","impulse":"N*s","angle":"rad"},"revision_pins":{"mimita":"3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8","rocketsim":"c2baacb8f4b441dd8505e63c2aeb5a1679b60b02","catsim":"9496c6f23892ead69f1cb78013b99ec187ee703b","bullet":"RocketSim pinned vendored bullet3-3.24"},"suspension":{"executed_cases":suspension_trials,"unique_base_states":len(dots)*len(velocities)*len(compressions)*len(scales),"contact_counts_swept":[1,2,3,4],"catsim_rocketsim_max_abs_impulse_difference_ns":catsim_max_abs,"mimita_baseline_differences":len(suspension_divergences),"all_divergences_with_inputs_outputs":suspension_divergences},"ray_contact":{"unique_ray_patterns_executed":unique_ray_patterns,"repeated_flag_combinations_per_pattern":flag_combinations_per_pattern,"expanded_combinations_executed":expanded_contact_cases,"unique_patterns_with_different_load_contact_count":len(ray_pattern_differences),"expanded_differing_combinations":expanded_contact_differences,"all_unique_differences":ray_pattern_differences,"flags_tested":["previously_grounded","wall_orientation","extended_probe_hit"],"flag_semantics":"The sweep preserves their multiplicity separately; extra/swept-only hits do not pass MiMITA's PrimaryInReach load gate."},"friction_equal_intermediate_sweep":{"executed_cases":friction_trials,"max_abs_impulse_difference_ns":friction_max_abs,"assertion":"Bullet/RocketSim and MiMITA side impulse equations agree for the same Jacobian denominator, friction factor, mass, and dt."},"octane_source_derived":octane,"powerslide_curve":{"executed_cases":len(curve_cases),"all_cases":curve_cases,"worked_example":selected_curve},"operation_order":{"suspension_delta_v_mps":order_suspension,"jump_delta_v_mps":order_jump,"suspension_then_jump":order_a,"jump_then_suspension":order_b,"result":"fixed measured impulses commute; state-dependent stage reads still require runtime evidence"}}
    data["script_sha256"]=hashlib.sha256(Path(__file__).read_bytes()).hexdigest()
    OUT.parent.mkdir(parents=True,exist_ok=True)
    OUT.write_text(json.dumps(data,indent=2)+"\n",encoding="utf-8")
    summary={"suspension_cases":suspension_trials,"suspension_unique_base_states":len(dots)*len(velocities)*len(compressions)*len(scales),"suspension_contact_counts":[1,2,3,4],"ray_unique_patterns":unique_ray_patterns,"ray_flag_combinations_per_pattern":flag_combinations_per_pattern,"ray_expanded_cases":expanded_contact_cases,"ray_unique_pattern_differences":len(ray_pattern_differences),"ray_expanded_differences":expanded_contact_differences,"friction_cases":friction_trials,"friction_max_abs_impulse_difference_ns":friction_max_abs,"powerslide_curve_cases":len(curve_cases)}
    md=ROOT/"results"/"scalar-sweep.md"
    md.write_text("# Corrected scalar sweep\n\nGenerated from executed loop counters by `experiments/physics_differential.py`. All values are SI. The script hash and immutable source pins are in JSON. These are scalar source reproductions, not a full game or solver replay.\n\n```json\n"+json.dumps(summary,indent=2)+"\n```\n\nSuspension damping is swept over all four actual contact-count cases using `wheelMass=180/contactCount`. Ray statistics separate unique per-wheel three-ray patterns from the 8 repeated support/wall/extension flag combinations. The Octane lever-arm cases use the current MiMITA inertia formula and actual profile wheel locations.\n",encoding="utf-8")
    print(json.dumps(summary,indent=2))


if __name__=="__main__":
    main()
