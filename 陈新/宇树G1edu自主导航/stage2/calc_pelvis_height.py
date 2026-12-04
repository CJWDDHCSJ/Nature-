import mujoco
import numpy as np

m = mujoco.MjModel.from_xml_path(
    '/home/yolo/g1_nav_ws/src/unitree_mujoco/unitree_robots/g1/g1_29dof.xml')
d = mujoco.MjData(m)

stand_q = np.array([
  -0.289837, -0.001602,  0.000964,  0.639346, -0.394338,  0.013112,
  -0.300294,  0.011053, -0.012562,  0.652070, -0.365800, -0.011245,
   0.000911,  0.000091, -0.000309,
   0.286974,  0.130029, -0.005848,  0.980729,  0.056913,  0.016706,  0.025658,
   0.293518, -0.134056,  0.017497,  0.981724, -0.121220, -0.003392, -0.039943])

d.qpos[7:7+29] = stand_q
d.qpos[2] = 0.0
mujoco.mj_forward(m, d)

# 找出脚踝 body 下的所有 geom（用 body_geomadr 和 body_geomnum）
for body_name in ['left_ankle_roll_link', 'right_ankle_roll_link']:
    bid = mujoco.mj_name2id(m, mujoco.mjtObj.mjOBJ_BODY, body_name)
    if bid < 0:
        print(f"{body_name}: body 未找到")
        continue
    
    geomadr = m.body_geomadr[bid]
    geomnum = m.body_geomnum[bid]
    print(f"\n{body_name}: geomadr={geomadr}, geomnum={geomnum}")
    
    for g in range(geomadr, geomadr + geomnum):
        z = d.geom_xpos[g][2]
        size = m.geom_size[g]
        # 对于 mesh geom，size 是 [0,0,0]，需要用 geom_rbound 估算
        print(f"  geom[{g}]: z={z:.6f}, size={size}, rbound={m.geom_rbound[g]:.6f}")
