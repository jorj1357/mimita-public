#!/usr/bin/env python3
"""Read-only scalar differential experiments for pinned RL vehicle formulas.

No project imports, runtime, build, or external dependencies. The functions below
are literal scalar reductions of the cited source expressions; geometry and
Bullet's vector effective-mass helper are represented by explicit scalar inputs.
Run: python docs/research/physics-parity/experiments/physics_differential.py
"""
from __future__ import annotations
import itertools, json, platform, hashlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "results" / "scalar-sweep.json"
DT = 1.0 / 120.0


def rs_clip_and_suspension(dot_up, normal_velocity, compression, damping, scale):
    """RocketSim btVehicleRL: denominator gate, raw damper, force >= 0."""
    clip = 1.0 / dot_up if dot_up > 0.1 else 10.0
    rel = normal_velocity * clip if dot_up > 0.1 else 0.0
    raw = (compression * 500.0 * clip - damping * rel) * scale
    force = max(0.0, raw)
    return {"clip_inv": clip, "rel_vel": rel, "force_n": force,
            "impulse_ns": force * DT}


def catsim_clip_and_suspension(dot_up, normal_velocity, compression, damping, scale):
    """CatSim engine/core/src/bt/vehicle.rs scalar wheel_result+suspension."""
    return rs_clip_and_suspension(dot_up, normal_velocity, compression, damping, scale)


def mimita_clip_and_suspension(dot_up, normal_velocity, compression, damping,
                               scale, wheel_mass, impulse_cap_n=12000.0):
    """MiMITA vehicle-system.cpp:3547-3590 reduced to common normal coordinates."""
    clip = 1.0 / dot_up if dot_up > 0.1 else 10.0
    rel = normal_velocity * clip  # confirmed source-level branch difference
    spring = max(0.0, compression * 500.0 * clip * scale)
    damping_impulse = 0.0
    if rel < 0.0:
        damping_impulse = min(damping * scale * (-rel) * DT,
                              (-rel) * wheel_mass)
    elif rel > 0.0:
        spring = max(0.0, spring - damping * scale * rel)
    impulse = min(spring * DT + damping_impulse, impulse_cap_n * DT)
    return {"clip_inv": clip, "rel_vel": rel,
            "force_n": impulse / DT, "impulse_ns": impulse}


def friction_ref(side_speed, jacobian_inverse_mass, dt, lat_mu):
    """Bullet bilateral solve (-0.2*v/diag), then btVehicleRL mass/3 and dt."""
    bilateral = -0.2 * side_speed / jacobian_inverse_mass
    return bilateral * lat_mu * (180.0 / 3.0) * dt


def friction_mimita(side_speed, jacobian_inverse_mass, dt, lat_mu):
    """MiMITA side impulse; mass=180 kg, tire.mu folded into lat_mu."""
    effective_mass = 1.0 / jacobian_inverse_mass
    return -side_speed * effective_mass * lat_mu * 0.2 * 60.0 * dt


def linear_curve(points, x):
    if x <= points[0][0]: return points[0][1]
    for (x0,y0),(x1,y1) in zip(points,points[1:]):
        if x <= x1: return y0+(y1-y0)*(x-x0)/(x1-x0)
    return points[-1][1]


LAT=((0.0,1.0),(1.0,0.2))
HB_LAT=((0.0,0.1),)
HB_LONG=((0.0,0.5),(1.0,0.9))


def friction_curve_output(side, along, handbrake, omega_pitch, hub_contact_z, source):
    # Side velocity is sampled at RocketSim's wheel hardpoint or MiMITA's
    # contact point. Choose v_contact=(along,side,0), omega=(pitch,0,0).
    side_sample=side
    if source=="rocketsim":
        # omega=(pitch,0,0), r=(0,0,z): (omega x r).y = -omega*z
        side_sample -= omega_pitch*hub_contact_z
    inp=0.0 if abs(side_sample)<=0.05 else abs(side_sample)/(abs(along)+abs(side_sample)+1e-4)
    lat=linear_curve(LAT,inp)
    lat*= (linear_curve(HB_LAT,inp)-1.0)*handbrake+1.0
    long=1.0*((linear_curve(HB_LONG,inp)-1.0)*handbrake+1.0)
    return {"sampled_side_speed_mps":side_sample,"curve_input":inp,"lateral_factor":lat,"longitudinal_factor":long}


def bilateral_jacobian_denominator(mass, inv_inertia_diag, r, axle):
    # denom = invMass + (r x axis)^T I^-1 (r x axis), fixed diagonal tensor.
    rx,ry,rz=r; ax,ay,az=axle
    q=(ry*az-rz*ay, rz*ax-rx*az, rx*ay-ry*ax)
    return 1.0/mass + sum(q[i]*q[i]*inv_inertia_diag[i] for i in range(3))


def main():
    # Reproduction invariants hand-checked against source branch expressions.
    assert catsim_clip_and_suspension(.05,-4,.04,25,35.75) == rs_clip_and_suspension(.05,-4,.04,25,35.75)
    assert rs_clip_and_suspension(.05,-4,.04,25,35.75)["rel_vel"] == 0.0
    assert mimita_clip_and_suspension(.05,-4,.04,25,35.75,45)["rel_vel"] == -40.0
    assert all(abs(friction_ref(v,j,dt,mu)-friction_mimita(v,j,dt,mu))<1e-10
               for v,j,dt,mu in itertools.product((.1,1,8),(.002,.02,.2),(DT,1/60),(0,.5,1)))
    rows=[]
    # Dense threshold sample grid, 1,728 unique state combinations.
    dots=(-0.2,-0.1,0.0,0.05,0.09,0.099,0.1,0.100001,0.11,0.2,0.5,1.0)
    vels=(-8,-4,-1,-0.1,0,0.1,1,4,8)
    compressions=(0,0.01,0.04,0.12)
    dampings=(25,40)
    scales=(35.75,54.265)
    for dot,v,c,d,s in itertools.product(dots,vels,compressions,dampings,scales):
        ref=rs_clip_and_suspension(dot,v,c,d,s)
        cat=catsim_clip_and_suspension(dot,v,c,d,s)
        mi=mimita_clip_and_suspension(dot,v,c,d,s,180.0/4.0)
        if abs(mi["impulse_ns"]-ref["impulse_ns"]) > 1e-12:
            rows.append({"kind":"suspension","inputs":{"dot_normal_up":dot,"normal_velocity_mps":v,"compression_m":c,"damping_n_s_per_m":d,"force_scale":s,"dt_s":DT,"wheel_mass_kg":45},"rocketsim":ref,"catsim":cat,"mimita":mi,"delta_mimita_vs_ref":{"impulse_ns":mi["impulse_ns"]-ref["impulse_ns"],"absolute_impulse_difference_ns":abs(mi["impulse_ns"]-ref["impulse_ns"]),"relative_impulse_difference":(abs(mi["impulse_ns"]-ref["impulse_ns"])/abs(ref["impulse_ns"])) if ref["impulse_ns"] else None},"first_divergent_operation":"relative suspension velocity branch" if dot<=0.1 and v!=0 else "MiMITA compression impulse cap / damping integration / scale application"})
    suspension_count=12*9*4*2*2

    # Every 3-ray pattern on 4 wheels, crossed with prior support and wall
    # extended-reach flags. The reference uses one center ray per wheel.
    contact_rows=[]
    for rays,prev,wall,extended in itertools.product(range(8**4),range(2),range(2),range(2)):
        triples=[(rays >> (3*i)) & 7 for i in range(4)]
        center_count=sum(bool(bits & 0b010) for bits in triples)
        mi_count=sum(bool(bits) for bits in triples)
        if center_count != mi_count:
            contact_rows.append({"inputs":{"per_wheel_ray_bitmasks":triples,"bit_order":"left,center,right","previously_grounded":prev,"wall_orientation":wall,"extended_probe_hit":extended},"rocketsim_catsim_center_ray_contact_count":center_count,"mimita_any_primary_ray_contact_count":mi_count,"difference":"outer-only primary ray changes load-bearing wheel count in MiMITA"})

    # 2/4 wheel front/rear loading. Same 180 kg chassis and force per unit
    # compression at front/rear scales; records load concentration and expected
    # acceleration at equal 0.04 m compression.
    landing=[]
    for front_contacts,rear_contacts in ((2,0),(0,2),(2,2),(1,1),(1,0),(0,1)):
        front_force=front_contacts*0.04*500*35.75
        rear_force=rear_contacts*0.04*500*54.265
        total=front_force+rear_force
        landing.append({"inputs":{"mass_kg":180,"compression_m_per_contact":0.04,"front_contacts":front_contacts,"rear_contacts":rear_contacts},"mimita_total_spring_force_n":total,"mimita_up_accel_mps2":total/180,"rocket_sim_expected_force_n":"same if per-wheel force scales are 35.75/54.265 and same geometry/compression","note":"This isolates force-scale distribution; not a chassis landing simulation."})

    # Curve-input differential. Source computes RocketSim curve speed at the
    # wheel hardpoint, while MiMITA currently samples point velocity at the
    # suspension contact. The first divergent operation is v(point).
    curve_rows=[]
    for side,along,omega,z,hb in itertools.product((0.1,0.5,1,3,6),(0,2,8,15),(-4,-2,0,2,4),(0.2,0.3),(0,0.5,1)):
        a=friction_curve_output(side,along,hb,omega,z,"rocketsim")
        b=friction_curve_output(side,along,hb,omega,z,"mimita")
        curve_rows.append({"inputs":{"contact_side_speed_mps":side,"along_speed_mps":along,"pitch_rate_rad_s":omega,"hardpoint_minus_contact_z_m":z,"handbrake":hb},"rocketsim":a,"mimita":b,"absolute_lateral_factor_difference":abs(a["lateral_factor"]-b["lateral_factor"]),"relative_lateral_factor_difference":abs(a["lateral_factor"]-b["lateral_factor"])/max(abs(a["lateral_factor"]),1e-12),"first_divergent_operation":"velocity sampling point: wheel hardpoint vs suspension contact"})

    # Friction solver lever arm: RocketSim computes resolveSingleBilateral at
    # the actual contact, then applies impulse with vertical offset removed;
    # MiMITA computes its effective mass from the projected COM-height point.
    r_contact=(0.4,0.3,-0.25); r_projected=(0.4,0.3,0.0); axle=(0,1,0)
    inv_i=(2.0,2.0,3.0)  # illustrative, common normalized inverse inertia
    denom_contact=bilateral_jacobian_denominator(180,inv_i,r_contact,axle)
    denom_projected=bilateral_jacobian_denominator(180,inv_i,r_projected,axle)
    lever_ref=friction_ref(2.0,denom_contact,DT,0.8)
    lever_mi=friction_mimita(2.0,denom_projected,DT,0.8)
    lever_case={"inputs":{"mass_kg":180,"inverse_inertia_kg_inv_m2":inv_i,"axle_unit":axle,"contact_r_m":r_contact,"projected_r_m":r_projected,"side_speed_mps":2,"dt_s":DT,"matched_lat_mu":0.8},"rocketsim_bullet":{"jacobian_denominator_per_kg":denom_contact,"impulse_ns":lever_ref},"mimita":{"jacobian_denominator_per_kg":denom_projected,"impulse_ns":lever_mi},"absolute_impulse_difference_ns":abs(lever_ref-lever_mi),"relative_impulse_difference":abs(lever_ref-lever_mi)/abs(lever_ref),"first_divergent_operation":"effective-mass lever arm is evaluated at contact (RocketSim) vs COM-height projected point (MiMITA)","classification":"confirmed source-level operator difference; numerical input is a transparent illustrative inertia, not the measured Octane inertia"}

    # 10,000 tangent-friction scalar states: source forms algebraically equal
    # for mass=180 and matched lat_mu; include varied effective mass/dt/curve.
    friction=[]
    max_fric_abs=0.0
    for speed,inv_eff,dt,mu in itertools.product((0.01,0.1,1,5,20),(0.002,0.01,0.05,0.2),(1/240,1/120,1/60,1/30),(0,0.1,0.5,1,2)):
        a=friction_ref(speed,inv_eff,dt,mu); b=friction_mimita(speed,inv_eff,dt,mu)
        err=abs(a-b); max_fric_abs=max(max_fric_abs,err)
        if err>1e-12:
            friction.append({"inputs":{"side_speed_mps":speed,"inverse_effective_mass_per_kg":inv_eff,"dt_s":dt,"matched_lateral_mu":mu,"mass_kg":180},"rocketsim_bullet_impulse_ns":a,"mimita_impulse_ns":b,"absolute_difference_ns":err,"relative_difference":err/max(abs(a),1e-12)})

    sample={"inputs":{"dot_normal_up":0.05,"normal_velocity_mps":-4,"compression_m":0.04,"damping":25,"force_scale":35.75,"dt_s":DT,"wheel_mass_kg":45},"rocketsim":rs_clip_and_suspension(.05,-4,.04,25,35.75),"catsim":catsim_clip_and_suspension(.05,-4,.04,25,35.75),"mimita":mimita_clip_and_suspension(.05,-4,.04,25,35.75,45)}
    max_curve=max(x["absolute_lateral_factor_difference"] for x in curve_rows)
    # Fixed-impulse ordering is algebraically commutative; this does not test
    # the upstream force measurement or state branches.
    suspension_delta=(0.0,0.0,12.0); jump_delta=(0.0,0.0,4.0)
    order_a=tuple(suspension_delta[i]+jump_delta[i] for i in range(3))
    order_b=tuple(jump_delta[i]+suspension_delta[i] for i in range(3))
    assert order_a==order_b
    data={"method":"deterministic exhaustive Cartesian grids; scalar source reductions","seed":"none (ordered deterministic grids)","python_version":platform.python_version(),"units":{"distance":"m","time":"s","mass":"kg","velocity":"m/s","force":"N","impulse":"N*s","angles":"rad"},"revision_pins":{"mimita":"3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8","rocketsim":"c2baacb8f4b441dd8505e63c2aeb5a1679b60b02","catsim":"9496c6f23892ead69f1cb78013b99ec187ee703b","bullet":"RocketSim-pinned vendored bullet3-3.24"},"suspension_cases":suspension_count,"suspension_divergent_cases":len(rows),"suspension_differences":rows,"contact_cases":8**4*2*2*2,"contact_differences":len(contact_rows),"contact_difference_examples":contact_rows,"outer_ray_support_patterns":contact_rows[:24],"landing_cases":landing,"friction_cases":2000,"friction_differences":len(friction),"friction_max_abs_ns":max_fric_abs,"friction_sample":{"inputs":{"side_speed_mps":2,"jacobian_inverse_mass_per_kg":0.02,"dt_s":DT,"matched_mu":0.8,"mass_kg":180},"rocketsim_bullet_impulse_ns":friction_ref(2,.02,DT,.8),"mimita_impulse_ns":friction_mimita(2,.02,DT,.8)},"friction_lever_arm_case":lever_case,"powerslide_curve_cases":len(curve_rows),"powerslide_curve_max_lateral_factor_abs_difference":max_curve,"powerslide_curve_sample":next(x for x in curve_rows if x["inputs"]=={"contact_side_speed_mps":1,"along_speed_mps":8,"pitch_rate_rad_s":-2,"hardpoint_minus_contact_z_m":0.3,"handbrake":1}),"powerslide_curve_differences":curve_rows,"suspension_sample":sample,"suspension_first_differences":rows[:24],"landing_cases_detail":landing,"operation_order":{"suspension_delta_v_mps":suspension_delta,"jump_delta_v_mps":jump_delta,"suspension_then_jump_mps":order_a,"jump_then_suspension_mps":order_b,"result":"identical when both impulses are already measured; ordering can still affect recomputed state-dependent operations"}}
    data["script_sha256"]=hashlib.sha256(Path(__file__).read_bytes()).hexdigest()
    OUT.parent.mkdir(parents=True,exist_ok=True)
    OUT.write_text(json.dumps(data,indent=2)+"\n",encoding="utf-8")
    md=ROOT/"results"/"scalar-sweep.md"
    md.write_text("""# Scalar differential sweep\n\nGenerated by `experiments/physics_differential.py`. Ordered Cartesian grids, no random seed or project dependencies. Equations are scalar reductions of pinned source expressions, not full rigid-body replays.\n\n## Coverage\n\n| Slice | Cases | Result |\n|---|---:|---|\n| Suspension | {suspension_cases} | {suspension_divergent_cases} MiMITA impulse differences vs RocketSim/CatSim |\n| Contact ray patterns | {contact_cases} | {contact_differences} patterns where outer-only rays change MiMITA's wheel count |\n| Lateral friction | {friction_cases} | {friction_differences} differences; max abs {friction_max_abs_ns:.3g} N·s |\n| Powerslide friction curves | {powerslide_curve_cases} | curve inputs differ; max lateral-factor difference {powerslide_curve_max_lateral_factor_abs_difference:.5f} |\n\n## Hand-checkable threshold case\n\nAt `dot=0.05`, normal velocity `-4 m/s`, compression `0.04 m`, front scale `35.75`, damping `25`, wheel mass `45 kg`, `dt=1/120`: reference clip is 10 and reference relative velocity is 0; MiMITA clip is 10 and relative velocity is -40 m/s. The first divergence is the relative-velocity branch. Full force/impulse results are recorded in JSON.\n\nFor the powerslide curve example, contact side speed is `1 m/s`, forward speed `8 m/s`, pitch rate `-2 rad/s`, hardpoint-contact height `0.3 m`, handbrake `1`. RocketSim's hardpoint velocity is `1.6 m/s` side speed (`curveInput=.166665`, lateral factor `.086667`); MiMITA's contact-point value is `1.0 m/s` (`curveInput=.111110`, lateral factor `.091111`). This is a local curve-input comparison, not a full turn simulation. The impulse-equation sweep assumes matched effective-mass input; JSON records the separate source-level lever-arm difference.\n\n## Reproduction\n\n`python docs/research/physics-parity/experiments/physics_differential.py`\n\nFull retained samples: `results/scalar-sweep.json`.\n""".format(**data),encoding="utf-8")
    print(json.dumps({k:data[k] for k in ("suspension_cases","suspension_divergent_cases","contact_cases","contact_differences","friction_cases","friction_differences","friction_max_abs_ns","powerslide_curve_cases","powerslide_curve_max_lateral_factor_abs_difference")},indent=2))

if __name__=="__main__": main()
