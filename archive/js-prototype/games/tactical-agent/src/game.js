import {
  createEngine,
  Entity,
  createBox,
  createPlane,
  createCylinder,
  createHumanoid,
  createConeMarker,
  createTextureFromCanvas,
  noiseTextureCanvas,
  gridTextureCanvas,
  resolveCircleAABBs,
  lineOfSight,
  inVisionCone,
  nearestWallDistance,
  dist2,
  clamp,
  angleLerp,
  wrapAngle,
} from "../../../3d-engine/src/index.js";
import { buildLevel } from "./level.js";

const PLAYER_RADIUS = 0.38;
const GUARD_RADIUS = 0.4;
const DISARM_TIME = 2.6;
const MISSION_TIME = 8 * 60;

const BRIEFING = [
  {
    from: "CONTROL",
    text: "Agent, this is Control. You are inside a shuttered munitions plant on the river. A timed charge is armed in the south assembly bay.",
  },
  {
    from: "CONTROL",
    text: "Patrols are live. Stay out of their cones. Walls and crates break sight. Hold SHIFT to crouch: you move slower, make less noise, and are harder to spot.",
  },
  {
    from: "AGENT",
    text: "If they see me?",
  },
  {
    from: "CONTROL",
    text: "They will call an alert. Radar jams while the floor is hot. Break contact, hide, and wait for the search to cool. You have a sidearm with limited rounds. Gunfire carries.",
  },
  {
    from: "CONTROL",
    text: "Reach the charge and hold E to disarm it. WASD or arrows to move. SPACE fires. P or ESC pauses. Move when you are ready.",
  },
];

function yawFromDir(x, z) {
  return Math.atan2(x, z);
}

export class TacticalAgentGame {
  constructor({ canvas, hudCanvas, testMode = false }) {
    this.testMode = testMode;
    this.engine = createEngine({
      canvas,
      hudCanvas,
      psx: true,
      internalWidth: 640,
      internalHeight: 360,
      preserveDrawingBuffer: true,
      clearColor: [0.04, 0.045, 0.05],
      fogColor: [0.06, 0.07, 0.075],
      fogNear: 16,
      fogFar: 38,
      ambient: [0.26, 0.28, 0.3],
      lightDir: [0.25, 0.9, 0.35],
    });
    this.level = buildLevel();
    this.mode = "briefing";
    this.briefingIndex = 0;
    this.briefingChars = 0;
    this.timeLeft = MISSION_TIME;
    this.alert = false;
    this.alertTimer = 0;
    this.evasionTimer = 0;
    this.message = "";
    this.messageTimer = 0;
    this.paused = false;
    this.tracers = [];
    this.noises = [];
    this._buildWorld();
    this._resetActors();
    this.engine.camera.snapFollow([this.player.x, 0, this.player.z]);
    this._bindDebug();
  }

  start() {
    this.engine.start({
      update: (dt) => this.update(dt),
      render: (alpha, frameDt) => this.render(alpha, frameDt),
    });
  }

  _buildWorld() {
    const { engine, level } = this;
    const gl = engine.renderer.gl;
    this.tex = {
      floor: createTextureFromCanvas(gl, gridTextureCanvas(64, [0.22, 0.24, 0.23], [0.16, 0.17, 0.16], 16)),
      wall: createTextureFromCanvas(gl, noiseTextureCanvas(64, [0.38, 0.39, 0.37], 0.08, 11)),
      crate: createTextureFromCanvas(gl, noiseTextureCanvas(64, [0.42, 0.3, 0.16], 0.1, 29)),
      metal: createTextureFromCanvas(gl, noiseTextureCanvas(64, [0.28, 0.32, 0.34], 0.07, 47)),
    };

    this.meshes = {
      floor: createPlane(level.width, level.depth, [1, 1, 1], level.width / 4),
      wallUnit: createBox(1, 1, 1, [1, 1, 1]),
      crate: createBox(1.25, 1.15, 1.25, [1, 1, 1]),
      press: createBox(1.5, 1.8, 1.5, [0.7, 0.72, 0.74]),
      tank: createCylinder(0.7, 2.2, 8, [0.45, 0.5, 0.48]),
      player: createHumanoid({
        suit: [0.2, 0.32, 0.48],
        skin: [0.78, 0.62, 0.48],
        accent: [0.1, 0.12, 0.16],
        boot: [0.08, 0.08, 0.1],
      }),
      guard: createHumanoid({
        suit: [0.46, 0.5, 0.24],
        skin: [0.7, 0.56, 0.42],
        accent: [0.22, 0.24, 0.16],
        boot: [0.12, 0.12, 0.1],
      }),
      marker: createConeMarker([1, 0.85, 0.2]),
      tracer: createBox(0.08, 0.08, 0.9, [1, 0.9, 0.4]),
      shadow: createPlane(0.9, 0.9, [0.05, 0.05, 0.05]),
      bomb: createBox(1.15, 0.7, 0.9, [0.28, 0.24, 0.18]),
      bombLamp: createBox(0.28, 0.18, 0.28, [1, 0.15, 0.1]),
    };

    engine.scene.add(new Entity({
      name: "floor",
      mesh: this.meshes.floor,
      texture: this.tex.floor,
      position: [level.width / 2, 0, level.depth / 2],
    }));

    for (const wall of level.walls) {
      engine.scene.add(new Entity({
        mesh: this.meshes.wallUnit,
        texture: this.tex.wall,
        position: [wall.x, wall.h / 2, wall.z],
        scale: [wall.w, wall.h, wall.d],
      }));
    }
    for (const crate of level.crates) {
      engine.scene.add(new Entity({
        mesh: this.meshes.crate,
        texture: this.tex.crate,
        position: [crate.x, crate.h / 2, crate.z],
      }));
    }
    for (const machine of level.machines) {
      engine.scene.add(new Entity({
        mesh: machine.kind === "press" ? this.meshes.press : this.meshes.tank,
        texture: this.tex.metal,
        position: [machine.x, machine.h / 2, machine.z],
      }));
    }

    this.bombEntity = engine.scene.add(new Entity({
      mesh: this.meshes.bomb,
      position: [level.bomb.x, 0.35, level.bomb.z],
    }));
    this.bombLamp = engine.scene.add(new Entity({
      mesh: this.meshes.bombLamp,
      position: [level.bomb.x, 0.78, level.bomb.z],
      unlit: true,
    }));

    this.playerShadow = engine.scene.add(new Entity({
      mesh: this.meshes.shadow,
      position: [level.spawn.x, 0.02, level.spawn.z],
    }));
    this.playerEntity = engine.scene.add(new Entity({
      mesh: this.meshes.player,
      position: [level.spawn.x, 0, level.spawn.z],
      scale: [1.55, 1.55, 1.55],
    }));

    this.guardViews = level.guards.map((g) => {
      const shadow = engine.scene.add(new Entity({
        mesh: this.meshes.shadow,
        position: [g.x, 0.02, g.z],
      }));
      const body = engine.scene.add(new Entity({
        mesh: this.meshes.guard,
        position: [g.x, 0, g.z],
        rotationY: g.yaw,
        scale: [1.55, 1.55, 1.55],
      }));
      const marker = engine.scene.add(new Entity({
        mesh: this.meshes.marker,
        position: [g.x, 2.55, g.z],
        visible: false,
        unlit: true,
        scale: [1.4, 1.4, 1.4],
      }));
      return { body, marker, shadow };
    });
  }

  _resetActors() {
    const spawn = this.level.spawn;
    this.player = {
      x: spawn.x,
      z: spawn.z,
      yaw: 0,
      health: 100,
      ammo: 12,
      crouch: false,
      fireCooldown: 0,
      stepTimer: 0,
      hugging: false,
      disarm: 0,
      alive: true,
    };
    this.guards = this.level.guards.map((g, i) => ({
      id: g.id,
      x: g.x,
      z: g.z,
      yaw: g.yaw,
      waypoints: g.waypoints,
      wp: 0,
      wait: 0.4 + i * 0.1,
      state: "patrol",
      suspicion: 0,
      lastKnown: null,
      searchTimer: 0,
      fireCooldown: 0.4,
      alive: true,
      viewIndex: i,
    }));
    this.timeLeft = MISSION_TIME;
    this.alert = false;
    this.alertTimer = 0;
    this.evasionTimer = 0;
    this.tracers = [];
    this.noises = [];
    this.player.disarm = 0;
    if (this.testMode) this.mode = "play";
  }

  restart() {
    this.engine.scene.entities = this.engine.scene.entities.filter((e) => !e.userData.ephemeral);
    this._resetActors();
    this.mode = "briefing";
    this.briefingIndex = 0;
    this.briefingChars = 0;
    this.paused = false;
    this._syncEntities();
  }

  skipBriefing() {
    this.mode = "play";
    this.briefingIndex = BRIEFING.length;
    this.engine.audio.unlock();
    this.engine.audio.startFactoryMusic();
  }

  update(dt) {
    const input = this.engine.input;
    if (input.wasPressed("KeyM")) this.engine.audio.setMuted(!this.engine.audio.muted);

    if (this.mode === "briefing") {
      this._updateBriefing(dt);
      this._syncEntities();
      return;
    }

    if (this.mode === "won" || this.mode === "lost") {
      if (input.wasPressed("KeyR") || input.wasPressed("Enter") || input.wasPressed("Space")) {
        this.restart();
      }
      this._syncEntities();
      return;
    }

    if (input.wasPressed("KeyP") || input.wasPressed("Escape")) {
      this.paused = !this.paused;
    }
    if (this.paused) {
      this._syncEntities();
      return;
    }

    this.timeLeft -= dt;
    if (this.timeLeft <= 0) {
      this.timeLeft = 0;
      this._lose("The charge detonated.");
      return;
    }

    this._updatePlayer(dt);
    this._updateGuards(dt);
    this._updateAlert(dt);
    this._updateTracers(dt);
    this._updateBomb(dt);
    if (this.messageTimer > 0) this.messageTimer -= dt;
    this._syncEntities();
    this._syncTracers();
  }

  _updateBriefing(dt) {
    const input = this.engine.input;
    if (input.wasPressed("Enter") || input.wasPressed("Space") || input.wasPressed("KeyE")) {
      this.engine.audio.unlock();
      const page = BRIEFING[this.briefingIndex];
      if (this.briefingChars < page.text.length) {
        this.briefingChars = page.text.length;
      } else if (this.briefingIndex < BRIEFING.length - 1) {
        this.briefingIndex++;
        this.briefingChars = 0;
        this.engine.audio.codecBeep();
      } else {
        this.skipBriefing();
        this.engine.audio.uiConfirm();
      }
    } else {
      const page = BRIEFING[this.briefingIndex];
      if (page && this.briefingChars < page.text.length) {
        this.briefingChars = Math.min(page.text.length, this.briefingChars + dt * 48);
      }
    }
  }

  _updatePlayer(dt) {
    const p = this.player;
    const input = this.engine.input;
    p.crouch = input.isDown("ShiftLeft") || input.isDown("ShiftRight") || input.isDown("KeyC");
    const axis = input.axis();
    const speed = p.crouch ? 1.85 : 3.7;
    let mx = axis.x;
    let mz = axis.z;

    const wall = nearestWallDistance(p.x, p.z, this.level.walls.map((w) => w.box));
    p.hugging = false;
    if (wall.dist < 0.62 && (mx !== 0 || mz !== 0)) {
      const into = mx * -wall.nx + mz * -wall.nz;
      if (into > 0.35) {
        p.hugging = true;
        mx *= 0.45;
        mz *= 0.45;
      }
    }

    if (mx !== 0 || mz !== 0) {
      p.yaw = yawFromDir(mx, mz);
      p.x += mx * speed * dt;
      p.z += mz * speed * dt;
      p.stepTimer -= dt;
      if (p.stepTimer <= 0) {
        this.engine.audio.footstep(p.crouch);
        this._emitNoise(p.x, p.z, p.crouch ? 2.2 : 6.5);
        p.stepTimer = p.crouch ? 0.42 : 0.28;
      }
    }

    const resolved = resolveCircleAABBs(p.x, p.z, PLAYER_RADIUS, this.level.blockers);
    p.x = clamp(resolved.x, PLAYER_RADIUS, this.level.width - PLAYER_RADIUS);
    p.z = clamp(resolved.z, PLAYER_RADIUS, this.level.depth - PLAYER_RADIUS);

    p.fireCooldown = Math.max(0, p.fireCooldown - dt);
    if ((input.wasPressed("Space") || input.wasPressed("KeyF")) && p.fireCooldown <= 0) {
      this._playerShoot();
    }

    const nearBomb = dist2(p.x, p.z, this.level.bomb.x, this.level.bomb.z) < 1.55;
    if (nearBomb && input.isDown("KeyE")) {
      p.disarm += dt;
      if (Math.floor(p.disarm * 6) !== Math.floor((p.disarm - dt) * 6)) this.engine.audio.disarmTick();
      if (p.disarm >= DISARM_TIME) this._win();
    } else {
      p.disarm = Math.max(0, p.disarm - dt * 1.6);
    }

    if (nearBomb && p.disarm <= 0) this._flash("Hold E to disarm the charge");
  }

  _playerShoot() {
    const p = this.player;
    if (p.ammo <= 0) {
      this._flash("No ammunition");
      this.engine.audio.tone({ freq: 180, dur: 0.05, gain: 0.04 });
      return;
    }
    p.ammo -= 1;
    p.fireCooldown = 0.28;
    this.engine.audio.unlock();
    this.engine.audio.gunshot();
    this._emitNoise(p.x, p.z, 20);

    const dx = Math.sin(p.yaw);
    const dz = Math.cos(p.yaw);
    const range = 14;
    let hitGuard = null;
    let hitDist = range;
    for (const g of this.guards) {
      if (!g.alive) continue;
      const gx = g.x - p.x;
      const gz = g.z - p.z;
      const proj = gx * dx + gz * dz;
      if (proj < 0.2 || proj > hitDist) continue;
      const px = p.x + dx * proj;
      const pz = p.z + dz * proj;
      if (dist2(px, pz, g.x, g.z) < 0.55 && lineOfSight(p.x, p.z, g.x, g.z, this.level.blockers)) {
        hitGuard = g;
        hitDist = proj;
      }
    }
    const wallHit = !lineOfSight(p.x, p.z, p.x + dx * hitDist, p.z + dz * hitDist, this.level.blockers);
    if (hitGuard && !wallHit) {
      hitGuard.alive = false;
      hitGuard.state = "down";
      this.engine.audio.hit();
      this._flash("Guard down");
    }
    this.tracers.push({
      x: p.x + dx * 0.6,
      z: p.z + dz * 0.6,
      yaw: p.yaw,
      life: 0.08,
    });
    this._alertNearby(p.x, p.z, 18, true);
  }

  _updateGuards(dt) {
    const p = this.player;
    for (const g of this.guards) {
      if (!g.alive) continue;
      const sees = this._guardSeesPlayer(g);
      if (sees) {
        const dist = dist2(g.x, g.z, p.x, p.z);
        const rate = (p.crouch ? 0.55 : 1) * (1.15 - dist / 14);
        g.suspicion = clamp(g.suspicion + dt * Math.max(0.25, rate), 0, 1);
        g.lastKnown = { x: p.x, z: p.z };
        if (g.suspicion >= 0.38 && g.state === "patrol") {
          g.state = "suspicious";
          this.engine.audio.suspicious();
        }
        if (g.suspicion >= 1) this._beginAlert(g);
      } else if (g.state === "patrol" || g.state === "suspicious") {
        g.suspicion = Math.max(0, g.suspicion - dt * 0.35);
        if (g.suspicion <= 0.05 && g.state === "suspicious") g.state = "patrol";
      }

      this._hear(g);

      if (g.state === "patrol") this._patrol(g, dt);
      else if (g.state === "suspicious") this._lookAround(g, dt);
      else if (g.state === "alert") this._chase(g, dt, sees);
      else if (g.state === "search") this._search(g, dt, sees);

      const resolved = resolveCircleAABBs(g.x, g.z, GUARD_RADIUS, this.level.blockers);
      g.x = resolved.x;
      g.z = resolved.z;

      if ((g.state === "alert" || g.state === "search") && sees) {
        g.fireCooldown -= dt;
        if (g.fireCooldown <= 0 && dist2(g.x, g.z, p.x, p.z) < 11) {
          this._guardShoot(g);
        }
      } else {
        g.fireCooldown = Math.max(0.2, g.fireCooldown - dt);
      }
    }
  }

  _guardSeesPlayer(g) {
    const p = this.player;
    if (!p.alive) return false;
    const range = p.crouch ? 5.6 : 9.2;
    const half = p.crouch ? 0.48 : 0.62;
    if (!inVisionCone(g.x, g.z, g.yaw, p.x, p.z, range, half)) return false;
    return lineOfSight(g.x, g.z, p.x, p.z, this.level.blockers);
  }

  _patrol(g, dt) {
    if (g.wait > 0) {
      g.wait -= dt;
      return;
    }
    const wp = g.waypoints[g.wp];
    const dx = wp.x - g.x;
    const dz = wp.z - g.z;
    const dist = Math.hypot(dx, dz);
    if (dist < 0.18) {
      g.wp = (g.wp + 1) % g.waypoints.length;
      g.wait = 0.55;
      return;
    }
    const speed = 1.55;
    g.yaw = angleLerp(g.yaw, yawFromDir(dx, dz), 1 - Math.exp(-8 * dt));
    g.x += (dx / dist) * speed * dt;
    g.z += (dz / dist) * speed * dt;
  }

  _lookAround(g, dt) {
    if (g.lastKnown) g.yaw = angleLerp(g.yaw, yawFromDir(g.lastKnown.x - g.x, g.lastKnown.z - g.z), 1 - Math.exp(-6 * dt));
    else g.yaw += dt * 1.4;
  }

  _chase(g, dt, sees) {
    const target = sees ? this.player : g.lastKnown;
    if (!target) {
      g.state = "search";
      g.searchTimer = 5;
      return;
    }
    const dx = target.x - g.x;
    const dz = target.z - g.z;
    const dist = Math.hypot(dx, dz);
    g.yaw = angleLerp(g.yaw, yawFromDir(dx, dz), 1 - Math.exp(-10 * dt));
    if (dist > 1.3) {
      g.x += (dx / dist) * 2.7 * dt;
      g.z += (dz / dist) * 2.7 * dt;
    }
    if (!sees) {
      g.state = "search";
      g.searchTimer = 6;
    }
  }

  _search(g, dt, sees) {
    if (sees) {
      g.state = "alert";
      return;
    }
    g.searchTimer -= dt;
    const target = g.lastKnown || { x: g.x, z: g.z };
    const dx = target.x - g.x;
    const dz = target.z - g.z;
    const dist = Math.hypot(dx, dz);
    if (dist > 0.4) {
      g.yaw = angleLerp(g.yaw, yawFromDir(dx, dz), 1 - Math.exp(-7 * dt));
      g.x += (dx / dist) * 2.0 * dt;
      g.z += (dz / dist) * 2.0 * dt;
    } else {
      g.yaw += dt * 1.8;
    }
    if (g.searchTimer <= 0) {
      g.state = "patrol";
      g.suspicion = 0;
      g.lastKnown = null;
    }
  }

  _hear(g) {
    for (const n of this.noises) {
      if (dist2(g.x, g.z, n.x, n.z) <= n.radius) {
        g.lastKnown = { x: n.x, z: n.z };
        if (n.radius >= 16) this._beginAlert(g);
        else if (g.state === "patrol") {
          g.state = "suspicious";
          g.suspicion = Math.max(g.suspicion, 0.45);
        }
      }
    }
  }

  _guardShoot(g) {
    g.fireCooldown = 0.85;
    this.engine.audio.gunshot();
    const p = this.player;
    const dx = Math.sin(g.yaw);
    const dz = Math.cos(g.yaw);
    this.tracers.push({ x: g.x + dx * 0.5, z: g.z + dz * 0.5, yaw: g.yaw, life: 0.08 });
    if (this._guardSeesPlayer(g) && Math.random() < 0.72) {
      p.health -= 14;
      this.engine.audio.hit();
      this._flash("Hit!");
      if (p.health <= 0) {
        p.health = 0;
        p.alive = false;
        this._lose("You were killed in action.");
      }
    }
  }

  _beginAlert(g) {
    if (g.state !== "alert") this.engine.audio.alert();
    g.state = "alert";
    g.suspicion = 1;
    this.alert = true;
    this.alertTimer = 0;
    this.evasionTimer = 0;
    this._flash("ALERT");
    for (const other of this.guards) {
      if (!other.alive || other === g) continue;
      if (dist2(other.x, other.z, g.x, g.z) < 16) {
        other.state = "alert";
        other.lastKnown = g.lastKnown || { x: this.player.x, z: this.player.z };
        other.suspicion = 1;
      }
    }
  }

  _alertNearby(x, z, radius, force) {
    for (const g of this.guards) {
      if (!g.alive) continue;
      if (dist2(g.x, g.z, x, z) <= radius) {
        g.lastKnown = { x, z };
        if (force) this._beginAlert(g);
      }
    }
  }

  _updateAlert(dt) {
    const anyAlert = this.guards.some((g) => g.alive && (g.state === "alert" || g.state === "search"));
    if (anyAlert) {
      this.alert = true;
      this.evasionTimer = 0;
    } else if (this.alert) {
      this.evasionTimer += dt;
      if (this.evasionTimer > 4.5) {
        this.alert = false;
        this._flash("Evasion complete. Radar restored.");
      }
    }
  }

  _updateTracers(dt) {
    for (const t of this.tracers) t.life -= dt;
    this.tracers = this.tracers.filter((t) => t.life > 0);
    this.noises = [];
  }

  _updateBomb() {
    const blink = (Math.sin(performance.now() / 180) + 1) * 0.5;
    this.bombLamp.tint = [1, 0.15 + blink * 0.2, 0.08];
  }

  _emitNoise(x, z, radius) {
    this.noises.push({ x, z, radius });
  }

  _syncTracers() {
    if (!this.tracerEntities) this.tracerEntities = [];
    while (this.tracerEntities.length < this.tracers.length) {
      const ent = this.engine.scene.add(new Entity({
        mesh: this.meshes.tracer,
        unlit: true,
        userData: { ephemeral: true },
      }));
      this.tracerEntities.push(ent);
    }
    this.tracerEntities.forEach((ent, i) => {
      const t = this.tracers[i];
      if (!t) {
        ent.visible = false;
        return;
      }
      ent.visible = true;
      ent.position[0] = t.x;
      ent.position[1] = 1.05;
      ent.position[2] = t.z;
      ent.rotationY = t.yaw;
    });
  }

  _win() {
    this.mode = "won";
    this.engine.audio.uiConfirm();
    this.engine.audio.stopMusic();
  }

  _lose(reason) {
    this.mode = "lost";
    this.loseReason = reason;
    this.engine.audio.explosion();
    this.engine.audio.stopMusic();
  }

  _flash(text) {
    this.message = text;
    this.messageTimer = 1.8;
  }

  _syncEntities() {
    const p = this.player;
    this.playerEntity.position[0] = p.x;
    this.playerEntity.position[2] = p.z;
    this.playerEntity.rotationY = p.yaw;
    this.playerEntity.scale[0] = 1.55;
    this.playerEntity.scale[1] = p.crouch ? 0.95 : 1.55;
    this.playerEntity.scale[2] = 1.55;
    this.playerEntity.position[1] = 0;
    this.playerEntity.visible = p.alive || this.mode !== "lost";
    this.playerShadow.position[0] = p.x;
    this.playerShadow.position[2] = p.z;
    this.playerShadow.visible = this.playerEntity.visible;

    this.guards.forEach((g, i) => {
      const view = this.guardViews[i];
      view.body.position[0] = g.x;
      view.body.position[2] = g.z;
      view.body.rotationY = g.yaw;
      view.shadow.position[0] = g.x;
      view.shadow.position[2] = g.z;
      if (!g.alive) {
        view.body.rotationX = Math.PI / 2;
        view.body.position[1] = 0.35;
        view.marker.visible = false;
        view.shadow.visible = false;
      } else {
        view.body.rotationX = 0;
        view.body.position[1] = 0;
        view.shadow.visible = true;
        const show = g.state === "suspicious" || g.state === "alert" || g.state === "search";
        view.marker.visible = show;
        view.marker.position[0] = g.x;
        view.marker.position[2] = g.z;
        view.marker.position[1] = 2.55;
        view.marker.tint = g.state === "suspicious" ? [1, 0.85, 0.2] : [1, 0.2, 0.15];
      }
    });
  }

  render(alpha, frameDt) {
    const dt = frameDt || 0.016;
    if (this.mode === "play" && !this.paused) {
      this.engine.camera.followTopDown([this.player.x, 0, this.player.z], dt);
    } else {
      this.engine.camera.followTopDown([this.player.x, 0, this.player.z], dt, { lag: 4 });
    }
    this.engine.drawScene();
    this._drawHud();
  }

  _drawHud() {
    const hud = this.engine.overlay;
    if (!hud) return;
    hud.clear();
    const w = hud.width;
    const h = hud.height;
    const p = this.player;

    hud.rect(0, 0, w, 36, "rgba(6,10,8,0.72)");
    hud.text("TACTICAL AGENT", 14, 10, { font: "16px monospace", color: "#d6e2b8" });
    hud.text(`HP ${Math.ceil(p.health)}`, 190, 11, { color: p.health > 30 ? "#cfe8a8" : "#e07060" });
    hud.text(`AMMO ${p.ammo}`, 270, 11, { color: "#d6e2b8" });
    const mm = String(Math.floor(this.timeLeft / 60)).padStart(2, "0");
    const ss = String(Math.floor(this.timeLeft % 60)).padStart(2, "0");
    hud.text(`TIME ${mm}:${ss}`, 360, 11, { color: this.timeLeft < 60 ? "#e07060" : "#d6e2b8" });
    hud.text(this.alert ? "STATUS  ALERT" : "STATUS  INFILTRATE", 470, 11, {
      color: this.alert ? "#ff6a55" : "#9fbe78",
    });
    hud.text(p.crouch ? "CROUCH" : p.hugging ? "WALL" : "STAND", 640, 11, { color: "#b7c4a4" });

    this._drawRadar(hud, w);

    hud.rect(0, h - 28, w, 28, "rgba(6,10,8,0.7)");
    hud.text("WASD move   SHIFT crouch   SPACE fire   E interact   P pause   M mute", 14, h - 20, {
      font: "12px monospace",
      color: "#9aaa88",
    });

    if (p.disarm > 0 && this.mode === "play") {
      const bw = 220;
      hud.rect(w / 2 - bw / 2, h - 64, bw, 14, "#1a2218");
      hud.rect(w / 2 - bw / 2, h - 64, bw * (p.disarm / DISARM_TIME), 14, "#d2b24a");
      hud.text("DISARMING", w / 2, h - 82, { align: "center", color: "#ead98a" });
    }

    if (this.messageTimer > 0 && this.mode === "play") {
      hud.text(this.message, w / 2, 48, { align: "center", font: "16px monospace", color: "#f0e2a0" });
    }

    if (this.mode === "briefing") this._drawBriefing(hud, w, h);
    if (this.paused && this.mode === "play") this._drawModal(hud, w, h, "PAUSED", "Press P or ESC to resume");
    if (this.mode === "won") this._drawModal(hud, w, h, "MISSION COMPLETE", "Charge disarmed. Press R to run it again.");
    if (this.mode === "lost") this._drawModal(hud, w, h, "GAME OVER", `${this.loseReason || "Mission failed."}  Press R to restart.`);
  }

  _drawRadar(hud, w) {
    const size = 148;
    const x = w - size - 16;
    const y = 48;
    hud.rect(x, y, size, size, this.alert ? "rgba(40,8,8,0.82)" : "rgba(8,16,12,0.82)");
    hud.strokeRect(x, y, size, size, this.alert ? "#a33" : "#6a8a55", 2);
    if (this.alert) {
      hud.text("RADAR JAMMED", x + size / 2, y + size / 2 - 8, { align: "center", color: "#ff6a55" });
      return;
    }
    const sx = size / this.level.width;
    const sz = size / this.level.depth;
    const ctx = hud.ctx;
    ctx.fillStyle = "#2a3328";
    for (const wall of this.level.walls) {
      ctx.fillRect(x + wall.box.minX * sx, y + wall.box.minZ * sz, wall.w * sx, wall.d * sz);
    }
    ctx.fillStyle = "#6a5430";
    for (const crate of this.level.crates) {
      ctx.fillRect(x + crate.box.minX * sx, y + crate.box.minZ * sz, crate.w * sx, crate.d * sz);
    }
    ctx.fillStyle = "#d23a2a";
    ctx.fillRect(x + this.level.bomb.x * sx - 2, y + this.level.bomb.z * sz - 2, 4, 4);

    for (const g of this.guards) {
      if (!g.alive) continue;
      const gx = x + g.x * sx;
      const gz = y + g.z * sz;
      ctx.fillStyle = g.state === "suspicious" ? "#e0c040" : "#d07040";
      ctx.beginPath();
      ctx.arc(gx, gz, 3, 0, Math.PI * 2);
      ctx.fill();
      ctx.strokeStyle = "rgba(220,160,60,0.55)";
      ctx.beginPath();
      ctx.moveTo(gx, gz);
      const range = 9.2 * sx;
      const canvasYaw = Math.PI / 2 - g.yaw;
      ctx.arc(gx, gz, range, canvasYaw - 0.62, canvasYaw + 0.62);
      ctx.closePath();
      ctx.stroke();
    }

    const px = x + this.player.x * sx;
    const pz = y + this.player.z * sz;
    ctx.fillStyle = "#d6f0a8";
    ctx.beginPath();
    ctx.moveTo(px + Math.sin(this.player.yaw) * 6, pz + Math.cos(this.player.yaw) * 6);
    ctx.lineTo(px + Math.sin(this.player.yaw + 2.5) * 4, pz + Math.cos(this.player.yaw + 2.5) * 4);
    ctx.lineTo(px + Math.sin(this.player.yaw - 2.5) * 4, pz + Math.cos(this.player.yaw - 2.5) * 4);
    ctx.fill();
  }

  _drawBriefing(hud, w, h) {
    hud.rect(0, 0, w, h, "rgba(2,6,4,0.78)");
    const boxW = Math.min(720, w - 48);
    const boxH = 280;
    const x = (w - boxW) / 2;
    const y = (h - boxH) / 2;
    hud.rect(x, y, boxW, boxH, "#07110c");
    hud.strokeRect(x, y, boxW, boxH, "#7d9a58", 2);
    hud.text("SECURE CHANNEL  140.85", x + 18, y + 16, { color: "#8fbf62", font: "14px monospace" });
    const page = BRIEFING[this.briefingIndex];
    hud.text(page.from, x + 18, y + 52, { color: "#d6e2b8", font: "16px monospace" });
    const shown = page.text.slice(0, Math.floor(this.briefingChars));
    hud.wrapText(shown, x + 18, y + 84, boxW - 36, 22, { color: "#c5d2b0", font: "15px monospace" });
    hud.text("ENTER / SPACE to continue", x + 18, y + boxH - 32, { color: "#7d9a58", font: "13px monospace" });
    hud.text("WASD move  SHIFT crouch  SPACE fire  E disarm  P pause", x + 18, y + boxH - 54, {
      color: "#9aaa88",
      font: "12px monospace",
    });
  }

  _drawModal(hud, w, h, title, subtitle) {
    hud.rect(0, 0, w, h, "rgba(0,0,0,0.55)");
    hud.text(title, w / 2, h / 2 - 24, { align: "center", font: "28px monospace", color: "#e8f0c8" });
    hud.text(subtitle, w / 2, h / 2 + 16, { align: "center", font: "14px monospace", color: "#c5d2b0" });
  }

  _bindDebug() {
    const game = this;
    window.__game = {
      ready: true,
      testMode: this.testMode,
      get mode() { return game.mode; },
      get paused() { return game.paused; },
      get alert() { return game.alert; },
      get ammo() { return game.player.ammo; },
      get health() { return game.player.health; },
      get player() { return { x: game.player.x, z: game.player.z, yaw: game.player.yaw, crouch: game.player.crouch }; },
      get guards() {
        return game.guards.map((g) => ({ id: g.id, x: g.x, z: g.z, yaw: g.yaw, state: g.state, alive: g.alive, suspicion: g.suspicion }));
      },
      skipBriefing() { game.skipBriefing(); },
      setPlayer(x, z, yaw = 0) {
        game.player.x = x;
        game.player.z = z;
        game.player.yaw = yaw;
        game._syncEntities();
      },
      setGuard(id, x, z, yaw) {
        const g = game.guards.find((gg) => gg.id === id);
        if (!g) return;
        g.x = x;
        g.z = z;
        if (yaw !== undefined) g.yaw = yaw;
        g.state = "patrol";
        g.wait = 999;
        game._syncEntities();
      },
      freezeGuard(id) {
        const g = game.guards.find((gg) => gg.id === id);
        if (g) g.wait = 9999;
      },
      teleportToBomb() {
        game.player.x = game.level.bomb.x;
        game.player.z = game.level.bomb.z + 1.1;
        game._syncEntities();
      },
      neutralizeGuards() {
        for (const g of game.guards) {
          g.alive = false;
          g.state = "down";
        }
        game.alert = false;
        game._syncEntities();
      },
      damage(n) {
        game.player.health -= n;
        if (game.player.health <= 0) {
          game.player.health = 0;
          game.player.alive = false;
          game._lose("You were killed in action.");
        }
      },
      sample() {
        return Array.from(game.engine.renderer.sampleCenter());
      },
      canvasSize() {
        return { w: game.engine.canvas.width, h: game.engine.canvas.height };
      },
    };
  }
}

export { BRIEFING, DISARM_TIME };
