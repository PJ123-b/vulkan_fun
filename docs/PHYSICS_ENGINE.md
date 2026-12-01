# Finite element engine

## Research choice

**Vertex Block Descent**, Anka He Chen, Ziheng Liu, Yin Yang, and Cem Yuksel, *ACM Transactions on Graphics* 43(4), Article 116, SIGGRAPH 2024, DOI `10.1145/3658179`. Sections 3.1–3.2 derive a position-based implicit Euler solve in which each vertex contributes a three-degree-of-freedom Newton block. Section 3.5 adds compliant contact to the same objective. Section 5 uses a logarithm-free Neo-Hookean material for solids and St. Venant–Kirchhoff (StVK) for cloth. A shared per-vertex solver covers both discretizations and gives a small, directly testable CPU reference. [Publication](https://doi.org/10.1145/3658179) · [Full paper](https://graphics.cs.utah.edu/research/projects/vbd/vbd-siggraph2024.pdf)

*Going Further With Vertex Block Descent*, B. Saillant, F. Zara, F. Jaillet, and G. Damiand, *Computer Animation and Virtual Worlds* 36(3), 2025, extends the discretization to general isoparametric elements and investigates substepping. Its discussion of linear tetrahedral locking motivates reporting a beam refinement test and treating near-incompressibility as a limitation. [Paper and supporting information](https://doi.org/10.1002/cav.70039)

*Augmented Vertex Block Descent*, Chris Giles, Elie Diaz, and Cem Yuksel, *ACM Transactions on Graphics* 44(4), Article 90, SIGGRAPH 2025, adds an augmented Lagrangian with dual updates and bounded contact/friction forces. It is relevant for hard constraints and deep stacks. The first CPU implementation uses the original VBD primal solve and finite contact stiffness. [Publication](https://doi.org/10.1145/3731195) · [Full paper](https://graphics.cs.utah.edu/research/projects/avbd/Augmented_VBD-SIGGRAPH25.pdf)

The volumetric model uses the logarithm-free stable Neo-Hookean form from Smith, de Goes, and Kim, *Stable Neo-Hookean Flesh Simulation*, *ACM Transactions on Graphics* 37(2), Article 12, 2018. The hinge discretization uses the rest edge and dual-area weighting of Grinspun, Hirani, Desbrun, and Schröder, *Discrete Shells*, SCA 2003. The periodic energy below is an implementation choice. The engine code was written for this repository. GLFW is the existing viewer dependency and is used under its zlib/libpng license. [Stable Neo-Hookean](https://doi.org/10.1145/3180491) · [Material derivation](https://graphics.pixar.com/library/StableElasticity/stable_neo_hookean_supplement.pdf) · [Discrete Shells](https://doi.org/10.2312/SCA03/062-067) · [GLFW license](https://www.glfw.org/license.html)

## Spatial discretization

In material coordinates $\mathbf X$, with density $\rho _0$ and force per unit mass $\mathbf b$, the continuum balance is

$$
\rho_0 \ddot{\mathbf x} = \operatorname{Div}_{\mathbf X}\mathbf P + \rho_0\mathbf b,
\qquad \mathbf F=\frac{\partial\mathbf x}{\partial\mathbf X},
\qquad \mathbf P=\frac{\partial\Psi}{\partial\mathbf F}.
$$

A linear simplex has affine shape functions $N_a$ with constant reference gradients $\mathbf g_a=\nabla N_a$. In a tetrahedron, $D_m=[X_1-X_0,X_2-X_0,X_3-X_0]$, and the last three shape gradients are the rows of $D_m^{-1}$. The first is the negative of their sum. The code evaluates $F=D_s D_m^{-1}=\sum_a x_a\otimes g_a$ using relative vertex positions. The tetrahedral term is $V_0\Psi(F)$ with $V_0=|\det D_m|/6$. The integrand is constant on each element, so one-point integration is exact for this term.

Mass is row-sum lumped from $M_{ab}=\int \rho_0 N_aN_b\,dV$. By partition of unity, each tetrahedron contributes $\rho _0 V_0/4$ to each incident vertex. Each cloth triangle contributes $\rho _0 A_0 t/3$, with reference area $A_0$ and physical thickness $t$. This preserves total mass and gives a diagonal inertial term in each vertex solve. The mesh constructor validates element indices, nondegenerate reference geometry, positive vertex mass, and surface topology. Internal tetrahedral faces are discarded from the contact and render surfaces.

### Volumetric material

Let $E_Y$ be Young's modulus, $\nu$ Poisson's ratio, $\mu =E_Y/[2(1+\nu )]$, and $\lambda =E_Y\nu /[(1+\nu )(1-2\nu )]$. With $J=\det F$ and $\kappa =\lambda +\mu$, the density and stress are

$$
\begin{aligned}
\Psi(F) &= \frac{\mu}{2}(\lVert F\rVert_F^2-3)-\mu(J-1)+\frac{\kappa}{2}(J-1)^2, \\
P(F) &= \mu F+[\kappa(J-1)-\mu]\operatorname{cof}(F).
\end{aligned}
$$

The linearization at $F=I$ gives the target Lamé constants. The determinant term resists volume change. The formulation evaluates at negative $J$ without a logarithm or $F^{-1}$. Per-vertex forces follow from $-V_0 P g_a$. Changing one vertex gives a rank-one update $F+\delta x_a\otimes g_a$, so $J$ is affine in $\delta x_a$ and $\partial J/\partial x_a=\operatorname{cof}(F)g_a=:q_a$. The exact diagonal vertex Hessian block is $V_0[\mu\lVert g_a\rVert^2 I+\kappa q_a q_a^T]$. This is the block needed by VBD, including for an inverted element.

### Cloth membrane and bending

Each cloth triangle has a two-dimensional orthonormal reference chart. Its $3\times 2$ deformation gradient gives Green strain $S=\tfrac12(F^T F-I_2)$. The membrane energy is $A_0 t[\mu\,S:S+\tfrac12\lambda_{2D}(\operatorname{tr}S)^2]$, with plane-stress $\lambda _{2D}=E_Y\nu /(1-\nu ^2)$. The gradient and $3\times3$ block Hessian follow by differentiating the two diagonal strains and one shear strain. A rigid rotation leaves $F^T F$ invariant.

Along each interior edge, the two triangle normals define a signed dihedral represented by $(c,s)=(\cos\theta,\sin\theta)$. The reference values are $(c_0,s_0)$. The bending rigidity is $D=E_Y t^3/[12(1-\nu ^2)]$, optionally scaled per cloth body. The hinge energy is

$$
E_b=\frac{w}{2}\left[(c-c_0)^2+(s-s_0)^2\right],
\qquad w=\frac{3D L_0^2}{A_0+A_1}.
$$

This is periodic and agrees to second order with $w(\theta-\theta_0)^2/2$ near the rest angle. For a flat reference it is evaluated through the squared chord between the face normals, with analytic first and second derivatives. Curved rest hinges use local second-order automatic differentiation. Both paths regularize the normal lengths near degeneracy using reference geometry scales. Moving pins impose position targets at the end of the substep. The optional wind load uses the projected relative air speed and current triangle area, distributes the pressure load to the corners, and holds it fixed during a substep.

## Implicit Euler and contact

For a substep $h$, previous positions $x^n$, velocities $v^n$, and fixed acceleration $a_{\rm ext}$, the predictor is $y=x^n+hv^n+h^2a_{\rm ext}$. The free positions minimize the incremental potential

$$
\Phi(x) = \frac{1}{2h^2}\lVert x-y\rVert_M^2
          + \frac{\gamma}{2h}\lVert x-x^n\rVert_M^2
          + E_{\rm elastic}(x)+E_{\rm contact}(x)+E_{\rm slip}(x).
$$

The second term implements mass-proportional velocity drag with coefficient $\gamma$. The solver starts at the drag-adjusted predictor and starts vertices involved in predicted penetration at their previous positions. A serial Gauss–Seidel sweep visits each free vertex with its neighbors held at their latest positions. It gathers the incident element and contact blocks and solves $H_{ii}\,\Delta x_i=-\nabla_i\Phi$ using Cholesky. For an indefinite or ill-conditioned block, it uses a diagonally shifted Hessian and can fall back to a scaled gradient direction. A local Armijo search accepts a decrease of the affected terms for the current frozen contact model. The new velocities are $v^{n+1}=(x^{n+1}-x^n)/h$.

The solver reports the largest residual force length on any free vertex, measured against the last frozen contact model. An optional absolute force tolerance can stop the sweeps after the contact refresh. Initial and final energies in the report use the same final contact terms and friction loads. Updating contact geometry or lagged friction changes the objective between sweeps.

### Broad phase, swept queries, and response

- A median-split AABB tree over swept triangle bounds finds vertex–triangle pairs. A second tree over swept edge bounds finds edge–edge pairs. Self-contact uses the same trees and excludes incident and one-ring neighbors.
- Narrow phase computes the closest barycentric or segment parameters for linearly moving features. Conservative advancement divides the current separation above the contact thickness by a relative-speed bound, then checks again. The bound is the largest relative vertex velocity between the features, which bounds the speed of any convex combination of the endpoints. Near grazing motion a capped query can keep an extra candidate. Endpoint edge contacts are handled by the vertex–triangle path. Closed-form signed distances handle planes, and swept queries find sphere contact tangents. Detection runs against the predictor and refreshes midway through the sweep budget to catch some solve-induced approaches.
- Each accepted pair supplies a unit normal $n$, signed weights $w_a$, and an offset $b$. The signed gap is $g=n\cdot\sum_a w_a x_a-b$. The contact energy is $k_c\min(g,0)^2/2$. Plane contacts use the exact signed gap. Sphere and mesh contacts freeze an affine gap from the witness for that substep. Derivatives therefore act on both sides of a deformable pair. Kinematic and static sides have no free position blocks.
- Friction uses the tangential projector $T=I-nn^T$ and the length $s=\lVert T\sum_a w_a(x_a-x^n_a)\rVert$. Its potential is $\mu _f N\varphi(s)$ with $N=k_c\max(0,-g)$ lagged at the start of a sweep. For $\epsilon =h\,v_{\rm slip}$, the regularization is $\varphi (s)=s^2/\epsilon -s^3/(3\epsilon ^2)$ below $\epsilon$ and $\varphi (s)=s-\epsilon /3$ above it. The gradient and local Hessian are analytic for the frozen load. The force approaches the Coulomb magnitude $\mu _f N$ during sliding and allows creep at small slip speeds.

### Paper-to-code mapping

| Source | Implementation | Relation |
| --- | --- | --- |
| VBD Eqs. (1)–(6), §3.1 | [`World::step`](../src/physics/vbd.cpp) | Mass-weighted implicit Euler, local energy restriction, position-to-velocity update |
| VBD Eqs. (7)–(9), §3.2 | [`localBlock`, `descentDirection`](../src/physics/vbd.cpp) | Exact force and block Hessian assembly, with shifted Cholesky and local line search |
| VBD §§3.3 and 3.7 | [`Inertia`, predictor and initialization](../src/physics/vbd.cpp) | Mass drag and impact-aware initialization used here |
| VBD §3.4 | [`World::setPin`](../src/physics/world.cpp) and [`World::step`](../src/physics/vbd.cpp) | Prescribed positional DOFs held outside the local solve |
| VBD Eq. (12), §§3.5–3.6 | [`detectContacts`, `Contact::block`](../src/physics/collision.cpp) | Quadratic penalty and lagged tangent friction, with a swept BVH and exact frozen regularized friction derivatives |
| VBD §5, stable Neo-Hookean and StVK | [`material.cpp`](../src/physics/material.cpp), [`elements.cpp`](../src/physics/elements.cpp) | Constitutive densities, reference simplex gradients, analytical diagonal blocks |
| *Discrete Shells*, §2 | [`HingeElement`](../src/physics/elements.cpp) | Dual-area weighting with a periodic angle potential and degenerate-length regularization |
| VBD §3.9 and §4 | [`expand.slang`](../shaders/physics/expand.slang), [`mesh_renderer.cpp`](../src/mesh_renderer.cpp) | Vulkan compute for render mesh expansion. The paper's parallel mechanics solver is future work |

## Vulkan execution

Each simulation step runs in double precision on the CPU. At a rendered frame the viewer converts unique positions to aligned `float4` records and updates the dynamic prefix of the current frame's mapped storage buffer. Topology and face colors are uploaded once per scene. Each compute invocation reads one triangle, derives a face normal, and writes three unique 32-byte vertex records. Disjoint output ranges avoid write races. A synchronization2 barrier orders compute storage writes before vertex attribute reads. Debug readback adds a host read dependency, waits for the frame fence, then compares all position and shaded-color components with the CPU implementation.

Two frame slots protect buffer reuse from in-flight GPU access. The depth attachments and presentation semaphores are indexed by swapchain image and rebuilt on resize after queue work completes. The CPU expansion path uses a mapped vertex buffer. It is available on graphics queues without compute support and via `--cpu-mesh`. Porting the actual VBD sweeps would require a color schedule for elastic couplings and a safe read/write strategy for dynamic contacts, as discussed in the VBD paper.

## Verification

Build and run the numerical suite with the [CPU instructions](../README.md#run-the-simulator-without-vulkan). For the graphics suite, configure the viewer with `-DVULKAN_FUN_TEST_VULKAN=ON` and run CTest on a Vulkan 1.4 driver with a display. In a Debug build, enable synchronization validation with environment variable `VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT` if the Khronos layer is installed. The viewer fixtures cover cube and drape compute, CPU mesh drawing, and the original triangle.

The numerical suite passed **13 groups** in a GNU C++ 14.2 Release build. `ctest -V` prints the measurements. Derivative errors use centered differences with displacement $2\times10^{-6}$ m and the component scale `max(1, abs(analytic), abs(numeric))`.

| Test | Measured result |
| --- | --- |
| Tet, inverted tet, membrane, flat/curved hinge, normal and friction derivatives | Worst scaled gradient error $1.58\times10^{-9}$, worst Hessian error $2.26\times10^{-8}$ |
| Constant strain patch | Interior residual $2.27\times10^{-11}$ N for tets and $7.91\times10^{-14}$ N for cloth |
| 32 free-fall steps at 5 and 20 ms | Maximum position difference from discrete implicit Euler $1.74\times10^{-14}$ m |
| Homogeneous uniaxial traction | 1659.4 Pa, equilibrium position error $7.46\times10^{-10}$ m |
| Stiff deforming cube, 2 and 70 sweeps at fixed step | Residual dropped from 4384.19 N to 0.00115 N, objective from 2308.49 J to 1895.00 J |
| Pinned inverted tetrahedron | $J=-0.66$ initially, $J=0.9887$ after recovery in this fixture |
| Cantilever | Tip displacement 19.12 mm on the coarse mesh and 49.82 mm on the finer mesh, compared with the 60.00 mm Euler–Bernoulli prediction |
| Cloth sag and anchors | 1.276 m center sag, static and moving pins reach their prescribed positions |
| Plane and friction | Minimum height 0.03322 m, horizontal COM speed decreased from 2.0 to −0.07285 m/s with friction. Frictionless final speed was 2.0000005 m/s |
| Two moving tetrahedral bodies | 14 active mesh contacts at peak, peak total momentum drift $3.95\times10^{-6}$ kg·m/s in an isolated collision |
| Sustained cube contact | 1200 steps over 10 simulated seconds, final maximum speed 0.00670 m/s and lowest vertex 0.02786 m above the geometric plane |

The tests also exercise swept vertex–triangle, edge–edge, and sphere through-crossings, self-contact and local adjacency exclusion, contact between cloth and solids, degenerate meshes, NaN forces, and infinite velocities.

The same CPU suite passed with AddressSanitizer and UndefinedBehaviorSanitizer enabled. The Linux Debug viewer passed all four Vulkan CTest fixtures on Mesa lavapipe under Xvfb, with the Khronos validation layer and synchronization validation enabled. The maximum absolute CPU–compute difference was `1.19209e-7` across 50 cube frames and 55 drape frames. A separate window test exercised scene switching and swapchain resize from 800×600 to 640×480 and checked that the cloth and surrounding geometry were visible after resize. A fresh LLVM-MinGW x64 Release cross-build linked `vulkan.exe`, `fem_demo.exe`, and `fem_tests.exe` and verified the checked-in shader staging path. Native Windows execution, the MSVC build, and discrete GPU testing remain unverified.

### Reproduce the CPU timings

Run a CPU-only Release build, then execute the following with each scene name. Append `--resolution 3` or `--resolution 4` for the cube refinement runs.

```sh
./out/cpu/fem_demo --scene cube --frames 180 --substeps 2 --iterations 12
```

The table reports the median of three runs of the mean wall time per simulated frame on an Intel Xeon Platinum 8573C cloud worker, GNU C++ 14.2 Release. The solver was serial. The timing includes contact detection, the substep statistics, and residual evaluation. Rendering and process startup are outside the timing.

| Scene | Vertices | Tetrahedra / cloth triangles | ms per frame | Peak active contacts | Minimum tet $J$ |
| --- | ---: | ---: | ---: | ---: | ---: |
| Cube | 27 | 48 / 0 | 0.61 | 9 | 0.362 |
| Cloth | 81 | 0 / 128 | 4.02 | 0 | — |
| Drape | 121 | 0 / 200 | 6.95 | 60 | — |
| Compression | 27 | 48 / 0 | 0.56 | 15 | 0.259 |
| Stack | 81 | 144 / 0 | 2.77 | 77 | 0.550 |
| Mixed | 108 | 48 / 128 | 6.25 | 79 | 0.788 |
| Cube, 3 cells per axis | 64 | 162 / 0 | 1.99 | 16 | 0.311 |
| Cube, 4 cells per axis | 125 | 384 / 0 | 4.36 | 25 | 0.164 |

The default stack peaked at 68 active mesh contacts. Its final residual was 10.08 N at the 12-sweep budget. The default cube reached 4.84 mm of penetration below the geometric plane during impact, then settled above it in the ten-second test. Contact counts and minimum height are useful alongside the force residual when choosing a timestep or mesh resolution.

## Current limits

- Contact is compliant with finite stiffness. The swept queries help detect through-crossings on the sampled linear paths. Finite stiffness, lagged contact frames, local adjacency filtering, and the fixed contact refresh schedule allow penetrations or missed contacts in difficult configurations. This engine has no intersection-free or inversion-free guarantee.
- Linear tetrahedra can lock near incompressibility, and per-pair contact stiffness changes how contact behaves as a mesh is refined. The stable material evaluates through inversion, with recovery depending on the configuration. The cloth model is isotropic and uses simple bending with a regularized normal at collapsed faces.
- The physics solve is a serial CPU reference. Vulkan compute currently covers render geometry and shading inputs. GPU VBD sweeps, AVBD's hard-contact multipliers, dynamic rigid-body mass and inertia, and general joints remain future work. Planes and spheres are fixed, and prescribed pins supply kinematic attachments. Fracture, plasticity, tearing, adaptive remeshing, and fluids are outside this implementation.
