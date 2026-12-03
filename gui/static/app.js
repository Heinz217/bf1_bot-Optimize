"use strict";

const MODULE_GROUPS = {
  weapons: ["mortar_nerf", "grenades", "fixed_weapons", "aircraft_anti_aa", "dense_contact"],
  support_vehicles: ["support", "vehicle_crew", "autoboard", "driver_retry"],
  tactics: ["dynamic_deploy", "frontline_fix", "stuck_recovery", "vault_optimization"],
};

const MODULE_META = {
  dense_contact: {subtitle: "使用进点投掷冷却。", badge: "投掷武器"},
  driver_retry: {subtitle: "无路线进展后重新尝试补位。", badge: "载具补位"},
  mortar_nerf: {
    subtitle: "控制每队迫击炮席位（0 = 禁止部署）、禁自动补弹与射速冷却。",
    badge: "武器限额",
  },
  grenades: {
    subtitle: "调整手雷最大投掷距离、接触反应速度、目标门槛与冷却（保留 14 m 下限防自雷）。",
    badge: "投掷武器",
  },
  fixed_weapons: {
    subtitle: "控制人机对防空炮（AA）、野战炮与重机枪（MG）的接近、上座与待机范围。",
    badge: "定点武器",
  },
  aircraft_anti_aa: {
    subtitle: "让友军/敌军飞机非驾驶席炮手主动压制有人占用的防空炮。",
    badge: "对空/反AA",
  },
  support: {
    subtitle: "医疗兵与支援兵主动丢医疗包、弹药箱的血量/备弹门槛、半径与冷却。",
    badge: "支援道具",
  },
  vehicle_crew: {
    subtitle: "移除 MarkV/A7V 白名单，支持本地人类司机载具补位与最多 8 席扫描。",
    badge: "载具补位",
  },
  autoboard: {
    subtitle: "让附近存活步兵人机主动上车补位（支持本地玩家驾驶载具）。",
    badge: "就近上车",
  },
  dynamic_deploy: {
    subtitle: "行动模式据点轮询与局部拥挤惩罚，缓解全员扎堆同一复活点。",
    badge: "行动部署",
  },
  frontline_fix: {
    subtitle: "修正行动进攻方在战区推进后继续滞留于已占领旧目标的问题（原子块）。",
    badge: "前线推进",
  },
  stuck_recovery: {
    subtitle: "加速低障碍/铁丝网卡死判定、缩短重寻路等待并优先侧向绕行。",
    badge: "绕障脱困",
  },
  vault_optimization: {
    subtitle: "v3.4：常规前进低位移时动态压低探测线并优化翻越高度窗口与冷却，减少矮墙/沙袋前犹豫。",
    badge: "翻越优化",
  },
};

const PARAM_LABELS = {
  random_bot_names: "随机人机名",
  ban_assault: "禁用 AI 突击兵",
  ban_medic: "禁用 AI 医疗兵",
  ban_support: "禁用 AI 支援兵",
  ban_scout: "禁用 AI 侦察兵",
  max_per_team: "每队精英兵上限",
  respawn_cooldown_s: "名额冷却（秒）",
  classes: "可部署职业",
  prefer_vcache_or_pcores: "CPU 亲和度模式",
  spread_infantry_path_work: "分摊步兵寻路",
  banned_weapons: "禁用 AI 武器",
  soldier_damage_percent: "士兵承伤倍率（%）",
  prefer_ammo_crate: "支援兵优先携带并自动投放弹药箱",
  max_distance_m: "距离上限",
  contact_mode: "接触时长模式",
  min_targets: "最少敌方目标数",
  cooldown_ticks: "冷却时间",
  heal_health_threshold: "医疗触发血量上限",
  search_radius_m: "支援搜索半径",
  max_vertical_diff_m: "允许高度差",
  ammo_reserve_threshold: "弹药触发备弹上限",
  remove_heal_score_bias: "移除医疗 -40 评分偏置",
  max_seat_limit: "最大席位扫描上限",
  max_horizontal_m: "自动上车水平距离",
  max_altitude_m: "自动上车高度差",
  team_vehicle_cap: "队伍载具人数阈值",
  team_limit: "每队迫击炮上限",
  disable_auto_refill: "禁止自动补弹（空弹自动离座）",
  dismount_cooldown_ticks: "离座后再部署冷却",
  failed_deploy_cooldown_ticks: "部署失败重试冷却",
  poll_interval_ticks: "迫击炮状态轮询间隔",
  post_shot_ticks: "AI 迫击炮射后间隔（值越大开火越慢，60–127）",
  no_discharge_retry_ticks: "未出弹重试间隔",
  aa_acquisition_range_m: "防空炮索敌距离",
  aa_priority_bonus: "防空炮优先加分",
  near_best_ratio: "近优据点轮询比例",
  crowding_weight: "局部拥挤惩罚权重",
  crowding_cap: "局部拥挤惩罚上限",
  allow_heavy_mg: "允许使用定点重机枪（Heavy MG）",
  no_target_approach_m: "无目标主动接近半径",
  standby_hold_m: "待机维持半径",
  max_height_diff_m: "定点武器高度差上限",
  sample_seconds: "停滞采样窗口",
  min_progress_m: "最小有效位移",
  total_stall_seconds: "累计停滞触发时间",
  obstruction_retry_ticks: "障碍后重算延迟",
  vault_fail_repath_ticks: "翻越失败重寻路延迟",
  prefer_lateral_detour: "优先 ±90° / ±135° 侧向绕行",
  low_motion_trigger_seconds: "低位移触发低探测时长",
  low_probe_height_m: "动态低探测线高度",
  low_motion_step_m: "低位移采样阈值",
  candidate_min_height_m: "候选障碍高度下限",
  candidate_max_height_m: "候选障碍高度上限",
  success_cooldown_ticks: "成功翻越冷却",
  probe_retry_ticks: "探测重试冷却基数",
  enable_auto_spot: "启用原生主动标记（ActiveSpot）",
  spot_infantry_range_m: "步兵标记距离上限",
  spot_vehicle_range_m: "载具标记距离上限",
  spot_aa_range_m: "占用中防空炮标记距离上限",
  spot_bot_cooldown_ms: "单个人机标记冷却",
  spot_target_cooldown_ms: "同一目标重复标记冷却",
  spot_max_per_sec: "每秒原生标记调用上限",
  spot_min_interval_ms: "两次标记最小间隔（毫秒）",
  spot_fail_cooldown_ms: "引擎拒绝后的标记冷却（毫秒）",
  spot_mounted_interval_ms: "乘员射线标记最小间隔（毫秒）",
};

const MOD_SWITCH_LABELS = {
  Grenades: "手雷模块（Grenades）",
  Support: "支援模块（Support）",
  Vehicles: "地面载具（Vehicles）",
  Behemoths: "战争巨兽（Behemoths）",
  Aircraft: "飞机空战（Aircraft）",
};

const MODE_LABELS = {
  Conquest0: "Conquest0 · 征服",
  Breakthrough0: "Breakthrough0 · 行动/突破",
  Rush0: "Rush0 · 突袭",
  Domination0: "Domination0 · 抢攻",
  TeamDeathMatch0: "TeamDeathMatch0 · 团队死斗",
  Frontlines0: "Frontlines0 · 前线",
  AirAssault0: "AirAssault0 · 空中突击",
};

const CAVE_COLORS = {
  vehicle_crew: "#d49b3b",
  autoboard: "#5397c9",
  support: "#4fa86a",
  dynamic_deploy: "#9b7bd8",
  fixed_weapons: "#db7b4b",
  mortar_nerf: "#d95a50",
  aircraft_anti_aa: "#49b3b8",
  frontline_fix: "#d6c04f",
  stuck_recovery: "#c96ea8",
  vault_optimization: "#5ec492",
};

const app = {
  schema: null,
  config: null,
  savedSignature: "",
  presets: [],
  preview: null,
  proxyStatus: null,
  gameDir: "",
  inspectData: null,
  appLogs: null,
  activeTab: "weapons",
  activePreviewFile: "bf1bot_patches.txt",
  previewTimer: null,
  reportingClientError: false,
};

function deepClone(obj) {
  return JSON.parse(JSON.stringify(obj));
}

function escapeHtml(text) {
  return String(text ?? "")
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;");
}

function fmtBytes(n) {
  if (n == null) return "—";
  if (n < 1024) return `${n} B`;
  if (n < 1024 * 1024) return `${(n / 1024).toFixed(1)} KB`;
  return `${(n / (1024 * 1024)).toFixed(2)} MB`;
}

function fmtValueHint(key, val, spec) {
  if (val == null) return "保留原值";
  if (key === "post_shot_ticks") return `${val} tick`;
  if (key.endsWith("_ticks")) {
    return `${val} tick (≈ ${(val / 60).toFixed(2)} s)`;
  }
  if (key.endsWith("_ms")) {
    return `${val} ms (${(val / 1000).toFixed(1)} s)`;
  }
  if (key.endsWith("_m") || key === "search_radius_m") {
    return `${val} m`;
  }
  if (key.endsWith("_seconds")) {
    return `${val} s`;
  }
  if (key === "heal_health_threshold") {
    return `< ${val}% HP`;
  }
  if (key === "ammo_reserve_threshold") {
    return `≤ ${val} 发`;
  }
  if (key === "team_limit") {
    return val === 0 ? "0 席（禁止部署）" : `${val} 席 / 队`;
  }
  if (key === "near_best_ratio") {
    return `${Math.round(val * 100)}%`;
  }
  if (key === "contact_mode") {
    return val === "fast" ? "0.8s / 0.4s" : "5.0s / 2.25s（原版）";
  }
  if (spec && spec.type === "float") {
    return String(val);
  }
  return String(val);
}

function floatStep(spec) {
  const span = (spec.max ?? 1) - (spec.min ?? 0);
  if (span <= 0.2) return 0.005;
  if (span <= 1.2) return 0.01;
  if (span <= 3) return 0.05;
  if (span <= 15) return 0.5;
  if (span <= 100) return 1;
  return 25;
}

async function api(method, url, body = undefined) {
  const opts = { method, headers: {} };
  if (body !== undefined) {
    opts.headers["Content-Type"] = "application/json";
    opts.body = JSON.stringify(body);
  }
  const resp = await fetch(url, opts);
  const reqId = resp.headers.get("X-Request-Id") || "";
  const data = await resp.json().catch(() => ({ error: `HTTP ${resp.status}` }));
  if (!resp.ok) {
    const trace = data.request_id || reqId;
    const baseMsg = data.error || (data.errors && data.errors.join("; ")) || `请求失败 (${resp.status})`;
    const err = new Error(trace ? `${baseMsg} [追踪号 ${trace}]` : baseMsg);
    err.requestId = trace;
    err.errorCategory = data.error_category || "";
    throw err;
  }
  return data;
}

async function reportClientError(payload) {
  if (app.reportingClientError) return;
  app.reportingClientError = true;
  try {
    await fetch("/api/logs/client-error", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({
        tab: app.activeTab,
        ...payload,
      }),
    });
  } catch (_) {
    // Ignore secondary reporting errors.
  } finally {
    app.reportingClientError = false;
  }
}

function toast(message, kind = "ok") {
  const stack = document.getElementById("toastStack");
  const el = document.createElement("div");
  el.className = `toast toast-${kind}`;
  el.textContent = message;
  stack.appendChild(el);
  setTimeout(() => {
    el.style.opacity = "0";
    el.style.transition = "opacity 0.25s ease";
    setTimeout(() => el.remove(), 260);
  }, 3400);
}

function showGlobalBanner(messages) {
  const banner = document.getElementById("globalBanner");
  if (!messages || !messages.length) {
    banner.classList.add("hidden");
    banner.textContent = "";
    return;
  }
  banner.classList.remove("hidden");
  banner.innerHTML = messages.map((m) => `<div>• ${escapeHtml(m)}</div>`).join("");
}

function updateDirtyIndicator() {
  const dirty = JSON.stringify(app.config) !== app.savedSignature;
  document.getElementById("dirtyIndicator").classList.toggle("hidden", !dirty);
}

function switchTab(tabId) {
  app.activeTab = tabId;
  document.querySelectorAll(".nav-item").forEach((btn) => {
    btn.classList.toggle("active", btn.dataset.tab === tabId);
  });
  document.querySelectorAll(".tab-panel").forEach((panel) => {
    panel.classList.toggle("active", panel.id === `tab-${tabId}`);
  });
  if (tabId === "applogs") {
    refreshAppLogs().catch(() => {});
  }
}

function schedulePreview() {
  updateDirtyIndicator();
  renderWeaponMatrix();
  renderNavBadges();
  clearTimeout(app.previewTimer);
  app.previewTimer = setTimeout(runPreview, 120);
}

async function runPreview() {
  try {
    const data = await api("POST", "/api/preview", { config: app.config });
    app.preview = data;
    renderTopStatus();
    renderCaveAndDiff();
    renderCodePreview();
    if (!data.valid) {
      showGlobalBanner(data.errors);
    } else {
      showGlobalBanner([]);
    }
  } catch (err) {
    showGlobalBanner([err.message]);
  }
}

/* ---------- Rendering: Top Status & Nav Badges ---------- */
function renderTopStatus() {
  const p = app.preview;
  const pillVal = document.getElementById("pillValidation");
  const pillCount = document.getElementById("pillPatchCount");
  const pillCave = document.getElementById("pillCaveUsage");
  const saveBtn = document.getElementById("btnSaveRepo");
  const deployBtn = document.getElementById("btnDeployGame");

  if (!p) return;
  if (p.valid) {
    pillVal.textContent = "校验通过";
    pillVal.className = "pill pill-ok";
    saveBtn.disabled = false;
    deployBtn.disabled = false;
  } else {
    pillVal.textContent = `校验失败 (${p.errors.length})`;
    pillVal.className = "pill pill-danger";
    saveBtn.disabled = true;
    deployBtn.disabled = true;
  }

  pillCount.textContent = `${p.row_count} / ${app.schema.baseline_rows} 条`;
  if (p.cave_map) {
    const used = p.cave_map.used_bytes;
    const total = p.cave_map.size;
    const pct = ((used / total) * 100).toFixed(1);
    pillCave.textContent = `${used} / ${total} B`;
    document.getElementById("sidebarCaveText").textContent = `${pct}%`;
    document.getElementById("sidebarCaveFill").style.width = `${Math.min(100, (used / total) * 100)}%`;
  }
  if (p.diff) {
    const totalDiff = p.diff.changed.length + p.diff.removed.length + p.diff.added.length;
    const base = app.schema.default_config;
    const config = p.config;
    const iniChanged = config && (Object.keys(base.rules).some(k => config.rules[k] !== base.rules[k])
      || Object.keys(base.elite_kits).some(k => config.elite_kits[k] !== base.elite_kits[k])
      || Object.keys(base.performance).some(k => config.performance[k] !== base.performance[k])
      || Object.keys(base.spot).some(k => config.spot[k] !== base.spot[k])
      || config.mortar_enabled !== base.mortar_enabled || config.mod_config.mode !== base.mod_config.mode
      || config.mod_config.bots !== base.mod_config.bots
      || Object.values(config.mod_config.bots_switches).some(value => value !== null));
    document.getElementById("navBadgeDiff").textContent = totalDiff ? `${totalDiff} 行改动` : iniChanged ? "配置已改" : "补丁行相同";
  }
}

function renderNavBadges() {
  if (!app.config) return;
  const m = app.config.modules;
  const countOn = (ids) => ids.filter((id) => m[id] && m[id].enabled).length;
  document.getElementById("navBadgeWeapons").textContent =
    `${countOn(MODULE_GROUPS.weapons)}/${MODULE_GROUPS.weapons.length}`;
  document.getElementById("navBadgeSupport").textContent =
    `${countOn(MODULE_GROUPS.support_vehicles)}/${MODULE_GROUPS.support_vehicles.length}`;
  document.getElementById("navBadgeTactics").textContent =
    `${countOn(MODULE_GROUPS.tactics)}/${MODULE_GROUPS.tactics.length}`;
  const spotOn = app.config.spot.enable_auto_spot;
  const badgeSpot = document.getElementById("navBadgeSpot");
  badgeSpot.textContent = spotOn ? "ON" : "OFF";
}

/* ---------- Rendering: Weapon Capability Matrix ---------- */
function renderWeaponMatrix() {
  if (!app.config) return;
  const infantry = document.getElementById("infantryLoadout");
  infantry.replaceChildren();
  for (const key of ["ban_assault", "ban_medic", "ban_support", "ban_scout", "banned_weapons"]) {
    infantry.appendChild(createParamControl(app.config.rules, key, app.schema.rules[key], false));
  }
  const m = app.config.modules;
  const spot = app.config.spot;
  const modSw = app.config.mod_config.bots_switches;

  const mortarBanned = m.mortar_nerf.enabled && (!app.config.mortar_enabled || m.mortar_nerf.team_limit === 0);
  const mortarLimited = m.mortar_nerf.enabled && m.mortar_nerf.team_limit > 0;
  const mgAllowed = m.fixed_weapons.enabled && m.fixed_weapons.allow_heavy_mg;
  const grenModOff = modSw.Grenades === false;

  const tiles = [
    {
      name: "迫击炮 Mortar",
      stateClass: mortarBanned ? "state-banned" : mortarLimited ? "state-limited" : "state-stock",
      stateText: mortarBanned ? "已禁止" : mortarLimited ? `限 ${m.mortar_nerf.team_limit} 席` : "原版 8 席",
      detail: m.mortar_nerf.enabled
        ? (m.mortar_nerf.disable_auto_refill ? "禁自动补弹 · 离座冷却" : "允许补弹")
        : "限制模块已关闭",
      targetCard: "card-mod-mortar_nerf",
      tab: "weapons",
    },
    {
      name: "手雷 Grenades",
      stateClass: grenModOff ? "state-banned" : m.grenades.enabled ? "state-active" : "state-stock",
      stateText: grenModOff ? "模组关闭" : m.grenades.enabled ? "已强化" : "原版",
      detail: m.grenades.enabled
        ? `14–${m.grenades.max_distance_m}m · ≥${m.grenades.min_targets}目标 · ${m.grenades.cooldown_ticks}t`
        : "原版 14–38m / ≥2目标",
      targetCard: "card-mod-grenades",
      tab: "weapons",
    },
    {
      name: "定点重机枪 MG",
      stateClass: mgAllowed ? "state-active" : "state-banned",
      stateText: mgAllowed ? "允许上座" : "禁用/原版",
      detail: m.fixed_weapons.enabled
        ? `接近 ${m.fixed_weapons.no_target_approach_m}m · 维持 ${m.fixed_weapons.standby_hold_m}m`
        : "定点武器模块已关闭",
      targetCard: "card-mod-fixed_weapons",
      tab: "weapons",
    },
    {
      name: "防空炮 / 野战炮",
      stateClass: m.fixed_weapons.enabled ? "state-active" : "state-stock",
      stateText: m.fixed_weapons.enabled ? "主动上座" : "原版",
      detail: m.aircraft_anti_aa.enabled
        ? `飞机反AA ${m.aircraft_anti_aa.aa_acquisition_range_m}m`
        : "飞机反AA已关闭",
      targetCard: "card-mod-aircraft_anti_aa",
      tab: "weapons",
    },
    {
      name: "医疗 / 弹药包",
      stateClass: modSw.Support === false ? "state-banned" : m.support.enabled ? "state-active" : "state-stock",
      stateText: modSw.Support === false ? "模组关闭" : m.support.enabled ? "主动投放" : "原版",
      detail: m.support.enabled
        ? `<${m.support.heal_health_threshold}%血 · ≤${m.support.ammo_reserve_threshold}弹 · ${m.support.search_radius_m}m`
        : "原版 <85% / ≤15 / 9m",
      targetCard: "card-mod-support",
      tab: "support_vehicles",
    },
    {
      name: "载具与乘员补位",
      stateClass: modSw.Vehicles === false ? "state-banned" : m.vehicle_crew.enabled ? "state-active" : "state-stock",
      stateText: modSw.Vehicles === false ? "模组关闭" : m.vehicle_crew.enabled ? `至多 ${m.vehicle_crew.max_seat_limit} 席` : "原版",
      detail: m.autoboard.enabled
        ? `自动上车 ${m.autoboard.max_horizontal_m}m / 队上限 ${m.autoboard.team_vehicle_cap}`
        : "自动上车已关闭",
      targetCard: "card-mod-vehicle_crew",
      tab: "support_vehicles",
    },
    {
      name: "原生自动标记",
      stateClass: spot.enable_auto_spot ? "state-active" : "state-stock",
      stateText: spot.enable_auto_spot ? "已启用" : "已关闭",
      detail: `步${spot.spot_infantry_range_m} / 车${spot.spot_vehicle_range_m} / AA${spot.spot_aa_range_m}m`,
      targetCard: "spotConfigCard",
      tab: "spot_mod",
    },
  ];

  const container = document.getElementById("weaponMatrix");
  container.innerHTML = tiles
    .map(
      (t, idx) => `
      <div class="matrix-tile ${t.stateClass}" data-idx="${idx}">
        <div class="matrix-top">
          <span class="matrix-name">${escapeHtml(t.name)}</span>
          <span class="matrix-state">${escapeHtml(t.stateText)}</span>
        </div>
        <div class="matrix-detail">${escapeHtml(t.detail)}</div>
      </div>`
    )
    .join("");

  container.querySelectorAll(".matrix-tile").forEach((el) => {
    el.addEventListener("click", () => {
      const tile = tiles[Number(el.dataset.idx)];
      switchTab(tile.tab);
      const card = document.getElementById(tile.targetCard);
      if (card) {
        card.scrollIntoView({ behavior: "smooth", block: "nearest" });
      }
    });
  });

  // Update quick toggle button label
  const banBtn = document.getElementById("btnToggleBanMortar");
  banBtn.textContent = "AI 迫击炮部署开关：" + (mortarBanned ? "关" : "开");
  banBtn.setAttribute("aria-pressed", String(!mortarBanned));
  const mgBtn = document.getElementById("btnToggleHeavyMg");
  mgBtn.textContent = mgAllowed ? "禁用定点重机枪" : "允许定点重机枪";
}

/* ---------- Rendering: Module Cards ---------- */
function renderModuleCard(modId) {
  const spec = app.schema.modules[modId];
  const cfg = app.config.modules[modId];
  const meta = MODULE_META[modId] || { subtitle: "", badge: "模块" };
  const enabled = Boolean(cfg.enabled);
  const paramEntries = Object.entries(spec.parameters || {});

  const card = document.createElement("div");
  card.className = `card ${enabled ? "" : "module-disabled"}`;
  card.id = `card-mod-${modId}`;

  const head = document.createElement("div");
  head.className = "card-head";
  head.innerHTML = `
    <div>
      <h3>
        <span>${escapeHtml(spec.title)}</span>
        <span class="module-tag">${escapeHtml(meta.badge)}</span>
      </h3>
      <p class="muted">${escapeHtml(meta.subtitle)}</p>
      <div class="module-meta">
        <span>ID: <code>${escapeHtml(modId)}</code></span>
        <span>·</span>
        <span>原子补丁块: <strong>${spec.patch_count}</strong> 条</span>
      </div>
    </div>
    <label class="switch" title="整体启用或关闭此原子补丁模块">
      <input type="checkbox" ${enabled ? "checked" : ""}>
      <span class="switch-slider"></span>
    </label>
  `;
  const toggleInput = head.querySelector("input[type=checkbox]");
  toggleInput.addEventListener("change", () => {
    cfg.enabled = toggleInput.checked;
    renderAllModuleGrids();
    schedulePreview();
  });
  card.appendChild(head);

  // Special status callouts
  if (modId === "mortar_nerf" && enabled && cfg.team_limit === 0) {
    const callout = document.createElement("div");
    callout.className = "module-callout callout-danger";
    callout.textContent = "当前每队上限为 0：人机将完全禁止通过部署路径架设迫击炮。";
    card.appendChild(callout);
  }
  if (modId === "frontline_fix") {
    const callout = document.createElement("div");
    callout.className = `module-callout ${enabled ? "callout-ok" : ""}`;
    callout.textContent = enabled
      ? "已启用全部 9 条前线推进判定与日志补丁（仅作用于行动模式进攻方，保留防守、撤退与手动小队指令）。"
      : "已关闭：行动模式进攻小队将恢复原版目标保持逻辑。";
    card.appendChild(callout);
  }

  if (paramEntries.length > 0) {
    const list = document.createElement("div");
    list.className = "param-list";
    for (const [key, pSpec] of paramEntries) {
      list.appendChild(createParamControl(cfg, key, pSpec, !enabled));
    }
    card.appendChild(list);
  }

  return card;
}

function createParamControl(targetObj, key, spec, disabled) {
  const row = document.createElement("div");
  const label = spec.label || PARAM_LABELS[key] || key;

  if (spec.type === "elite_classes") {
    row.className = "param-row";
    const group = document.createElement("fieldset");
    group.className = "elite-classes";
    const title = document.createElement("legend");
    title.textContent = label;
    group.appendChild(title);
    const controls = Object.entries(spec.choices).map(([id, name]) => {
      const option = document.createElement("label");
      const box = document.createElement("input");
      box.type = "checkbox";
      box.value = id;
      box.checked = targetObj[key].split(",").includes(id);
      option.append(box, " " + name + " ");
      group.appendChild(option);
      return box;
    });
    group.addEventListener("change", () => {
      targetObj[key] = controls.filter(box => box.checked).map(box => box.value).join(",");
      schedulePreview();
    });
    const help = document.createElement("div");
    help.className = "param-desc";
    help.textContent = spec.description;
    row.append(group, help);
    return row;
  }

  if (spec.type === "weapon_ids") {
    row.className = "param-row";
    const caption = document.createElement("label");
    caption.className = "param-label";
    caption.textContent = label;
    const input = document.createElement("input");
    input.type = "text";
    input.id = "rule-" + key;
    caption.htmlFor = input.id;
    input.value = targetObj[key];
    input.disabled = disabled;
    input.placeholder = "RemingtonM10, ColtM1911";
    input.addEventListener("input", () => { targetObj[key] = input.value; schedulePreview(); });
    const help = document.createElement("div");
    help.className = "param-desc";
    help.textContent = spec.description;
    row.append(caption, input, help);
    return row;
  }

  if (spec.type === "bool") {
    row.className = "param-row param-inline";
    row.innerHTML = `
      <div>
        <div class="param-label">${escapeHtml(label)}</div>
        <div class="param-desc">${escapeHtml(spec.description || "")}</div>
      </div>
      <label class="switch">
        <input type="checkbox" ${targetObj[key] ? "checked" : ""} ${disabled ? "disabled" : ""}>
        <span class="switch-slider"></span>
      </label>
    `;
    const cb = row.querySelector("input");
    cb.setAttribute("aria-label", label);
    cb.addEventListener("change", () => {
      targetObj[key] = cb.checked;
      schedulePreview();
    });
    return row;
  }

  row.className = "param-row";
  const head = document.createElement("div");
  head.className = "param-head";
  const lblEl = document.createElement("span");
  lblEl.className = "param-label";
  lblEl.textContent = label;
  const hintEl = document.createElement("span");
  hintEl.className = "param-hint";
  hintEl.textContent = fmtValueHint(key, targetObj[key], spec);
  head.append(lblEl, hintEl);
  row.appendChild(head);

  if (spec.type === "enum") {
    const seg = document.createElement("div");
    seg.className = "segmented";
    for (const choice of spec.choices) {
      const btn = document.createElement("button");
      btn.type = "button";
      btn.disabled = disabled;
      btn.className = `seg-btn ${targetObj[key] === choice ? "active" : ""}`;
      if (key === "max_distance_m") {
        btn.textContent = `${choice} m`;
      } else if (key === "contact_mode") {
        btn.textContent = choice === "fast" ? "快速 (0.8 / 0.4s)" : "原版 (5.0 / 2.25s)";
      } else if (key === "prefer_vcache_or_pcores") {
        btn.textContent = {auto: "自动", force: "强制优选", all: "全部核心", off: "关闭"}[choice];
      } else {
        btn.textContent = String(choice);
      }
      btn.addEventListener("click", () => {
        targetObj[key] = choice;
        seg.querySelectorAll(".seg-btn").forEach((b) => b.classList.remove("active"));
        btn.classList.add("active");
        hintEl.textContent = fmtValueHint(key, choice, spec);
        schedulePreview();
      });
      seg.appendChild(btn);
    }
    row.appendChild(seg);
  } else {
    // int or float slider + number input
    const isInt = spec.type === "int";
    const step = isInt ? (spec.max - spec.min >= 1000 ? 10 : 1) : floatStep(spec);
    const wrap = document.createElement("div");
    wrap.className = "slider-control";

    const slider = document.createElement("input");
    slider.type = "range";
    slider.min = String(spec.min);
    slider.max = String(spec.max);
    slider.step = String(step);
    slider.value = String(targetObj[key]);
    slider.disabled = disabled;

    const num = document.createElement("input");
    num.type = "number";
    num.className = "num-input";
    num.min = String(spec.min);
    num.max = String(spec.max);
    num.step = String(isInt ? 1 : step);
    num.value = String(targetObj[key]);
    num.disabled = disabled;
    num.setAttribute("aria-label", label);

    const applyNum = (raw) => {
      const parsed = isInt ? parseInt(raw, 10) : parseFloat(raw);
      if (Number.isNaN(parsed)) return;
      const clamped = Math.min(spec.max, Math.max(spec.min, parsed));
      const finalVal = isInt ? Math.round(clamped) : Math.round(clamped * 1000) / 1000;
      targetObj[key] = finalVal;
      slider.value = String(finalVal);
      num.value = String(finalVal);
      hintEl.textContent = fmtValueHint(key, finalVal, spec);
      if (key === "team_limit") {
        // Re-render card callout when toggling mortar limit to/from 0
        renderAllModuleGrids();
      }
      schedulePreview();
    };

    slider.addEventListener("input", () => applyNum(slider.value));
    if (key === "respawn_cooldown_s") num.addEventListener("input", () => {
      if (num.value !== "" && num.validity.valid) {
        targetObj[key] = num.valueAsNumber;
        hintEl.textContent = fmtValueHint(key, targetObj[key], spec);
        schedulePreview();
      }
    });
    num.addEventListener("change", () => applyNum(num.value));
    if (key !== "respawn_cooldown_s") wrap.appendChild(slider);
    wrap.appendChild(num);
    row.appendChild(wrap);
  }

  if (spec.description) {
    const desc = document.createElement("div");
    desc.className = "param-desc";
    desc.textContent = spec.description;
    row.appendChild(desc);
  }
  return row;
}

function renderAllModuleGrids() {
  const renderGroup = (containerId, modIds) => {
    const el = document.getElementById(containerId);
    el.innerHTML = "";
    for (const id of modIds) {
      if (app.schema.modules[id]) {
        el.appendChild(renderModuleCard(id));
      }
    }
  };
  renderGroup("weaponsModuleGrid", MODULE_GROUPS.weapons);
  renderGroup("supportVehiclesGrid", MODULE_GROUPS.support_vehicles);
  renderGroup("tacticsGrid", MODULE_GROUPS.tactics);
}

/* ---------- Rendering: Weapon Extensions ---------- */
function renderWeaponExtensions() {
  const grid = document.getElementById("weaponExtensionsGrid");
  const list = app.schema.weapon_extensions || [];
  grid.innerHTML = "";
  for (const ext of list) {
    const available = ext.status === "available";
    const card = document.createElement("div");
    card.className = `ext-card ${available ? "ext-available" : ""}`;
    if (available) {
      const checked = Boolean(app.config.weapon_extensions[ext.id]);
      card.innerHTML = `
        <div class="ext-head">
          <strong>${escapeHtml(ext.title)}</strong>
          <label class="switch">
            <input type="checkbox" ${checked ? "checked" : ""}>
            <span class="switch-slider"></span>
          </label>
        </div>
        <p class="ext-desc">${escapeHtml(ext.description)}</p>
        <div class="module-meta"><span>补丁数: ${ext.patch_count}</span></div>
      `;
      const cb = card.querySelector("input");
      cb.addEventListener("change", () => {
        if (cb.checked) app.config.weapon_extensions[ext.id] = true;
        else delete app.config.weapon_extensions[ext.id];
        schedulePreview();
      });
    } else {
      card.innerHTML = `
        <div class="ext-head">
          <strong>${escapeHtml(ext.title)}</strong>
          <span class="pill pill-info">预留扩展槽</span>
        </div>
        <p class="ext-desc">${escapeHtml(ext.description)}</p>
      `;
    }
    grid.appendChild(card);
  }
}

/* ---------- Rendering: AutoSpot + Proxy Status + Mod Config ---------- */
function renderSpotAndModTab() {
  // 1. AutoSpot card
  const spotCard = document.getElementById("spotConfigCard");
  spotCard.innerHTML = "";
  const spotEnabled = Boolean(app.config.spot.enable_auto_spot);
  const head = document.createElement("div");
  head.className = "card-head";
  head.innerHTML = `
    <div>
      <h3>v3.3 原生主动标记（ActiveSpot）</h3>
      <p class="muted">通过代理层调用服务端原生 <code>ActiveSpot</code>，由游戏自己渲染 3D 红标与小地图红点。</p>
    </div>
    <label class="switch">
      <input type="checkbox" ${spotEnabled ? "checked" : ""}>
      <span class="switch-slider"></span>
    </label>
  `;
  head.querySelector("input").addEventListener("change", (e) => {
    app.config.spot.enable_auto_spot = e.target.checked;
    renderSpotAndModTab();
    schedulePreview();
  });
  spotCard.appendChild(head);

  const spotList = document.createElement("div");
  spotList.className = "param-list";
  for (const [key, spec] of Object.entries(app.schema.spot)) {
    if (key === "enable_auto_spot") continue;
    spotList.appendChild(createParamControl(app.config.spot, key, spec, !spotEnabled));
  }
  spotCard.appendChild(spotList);

  // 2. Proxy status card
  renderProxyStatusCard();

  const rulesCard = document.getElementById("rulesCard");
  rulesCard.innerHTML = `<div class="card-head"><div><h3>离线对局设置</h3><p class="muted">部署到游戏目录后，重启离线游戏生效。这些设置需要配套的代理 DLL。</p></div></div>`;
  const rulesList = document.createElement("div");
  rulesList.className = "param-list";
  for (const [key, spec] of Object.entries(app.schema.rules)) {
    if (key.startsWith("ban_") || key === "banned_weapons") continue;
    rulesList.appendChild(createParamControl(app.config.rules, key, spec, false));
  }
  rulesCard.appendChild(rulesList);

  const eliteCard = document.getElementById("eliteCard");
  eliteCard.innerHTML = `
    <div class="card-head"><div><h3>精英兵部署</h3><p class="muted">分别选择谁可以直接部署。修改后点「部署到游戏」，再从控制台启动游戏。</p></div></div>
    <details class="fold"><summary>首次准备 Frosty 资源方案</summary>
      <p>在 Frosty Mod Manager 中复制平时使用的方案，保留原有模组和顺序。按勾选项准备相应方案，人机包和玩家包均需 1.1.0 或更高版本。</p>
      <ul><li>只开人机时，给 <code>BF1Bot-Elite-AI</code> 追加 <code>BF1-Bot-Elite-Deploy.fbmod</code>。</li>
      <li>只开玩家时，给 <code>BF1Bot-Elite-Player</code> 追加 <code>BF1-Player-Elite-Menu.fbmod</code>。</li>
      <li>同时开启时，给 <code>BF1Bot-Elite-Both</code> 追加两个包。</li></ul>
      <p>人机名额设为 0 或职业全未勾选时，按关闭人机处理。在 Frosty 中应用方案后即可从配置台启动。两项都关闭时沿用原启动方式。需要暂时跳过方案时，可在部署页点「按原方式启动本次游戏」。</p>
    </details>`;
  const eliteList = document.createElement("div");
  eliteList.className = "param-list";
  for (const [key, spec] of Object.entries(app.schema.elite_kits)) {
    eliteList.appendChild(createParamControl(app.config.elite_kits, key, key === "enabled" ? {...spec, label: "人机可部署精英兵"} : key === "player_enabled" ? {...spec, label: "玩家可从部署界面选择精英兵"} : spec, false));
  }
  eliteCard.appendChild(eliteList);

  const performance = document.getElementById("performanceSettings");
  performance.replaceChildren(...Object.entries(app.schema.performance).map(([key, spec]) =>
    createParamControl(app.config.performance, key, spec, false)));

  // 3. Mod config card
  const modCard = document.getElementById("modConfigCard");
  modCard.innerHTML = `
    <div class="card-head">
      <div>
        <h3>原模组配置（config.txt / [Bots] 开关）</h3>
        <p class="muted">留空或选择「保留原值」时，部署不会改动游戏原有 <code>config.txt</code> 对应项；需在部署页勾选“同步更新 config.txt”才会写入。</p>
      </div>
    </div>
  `;
  const list = document.createElement("div");
  list.className = "param-list";

  // bots count
  const botsRow = document.createElement("div");
  botsRow.className = "param-row";
  botsRow.innerHTML = `
    <div class="param-head">
      <span class="param-label">初始人机数量（bots）</span>
      <span class="param-hint" id="modBotsHint">${app.config.mod_config.bots == null ? "保留原值" : `${app.config.mod_config.bots} 人机`}</span>
    </div>
    <div class="dir-bar">
      <input type="number" id="modBotsInput" min="0" max="255" placeholder="留空 = 保留文件现有值" value="${app.config.mod_config.bots ?? ""}">
      <button type="button" class="btn btn-ghost btn-sm" id="btnClearModBots">保留原值</button>
    </div>
  `;
  const botsInput = botsRow.querySelector("#modBotsInput");
  const botsHint = botsRow.querySelector("#modBotsHint");
  botsInput.addEventListener("change", () => {
    const raw = botsInput.value.trim();
    if (raw === "") {
      app.config.mod_config.bots = null;
    } else {
      const n = Math.max(0, Math.min(255, parseInt(raw, 10) || 0));
      app.config.mod_config.bots = n;
      botsInput.value = String(n);
    }
    botsHint.textContent = app.config.mod_config.bots == null ? "保留原值" : `${app.config.mod_config.bots} 人机`;
    schedulePreview();
  });
  botsRow.querySelector("#btnClearModBots").addEventListener("click", () => {
    app.config.mod_config.bots = null;
    botsInput.value = "";
    botsHint.textContent = "保留原值";
    schedulePreview();
  });
  list.appendChild(botsRow);

  // mode selector
  const modeRow = document.createElement("div");
  modeRow.className = "param-row";
  const modeChoices = app.schema.mod_config.mode.choices || [];
  modeRow.innerHTML = `
    <div class="param-head">
      <span class="param-label">默认对局模式（mode）</span>
      <span class="param-hint">${escapeHtml(app.config.mod_config.mode || "保留原值")}</span>
    </div>
    <select id="modModeSelect">
      <option value="">（保留文件现有值）</option>
      ${modeChoices
        .map(
          (m) =>
            `<option value="${escapeHtml(m)}" ${app.config.mod_config.mode === m ? "selected" : ""}>${escapeHtml(MODE_LABELS[m] || m)}</option>`
        )
        .join("")}
    </select>
  `;
  modeRow.querySelector("#modModeSelect").addEventListener("change", (e) => {
    app.config.mod_config.mode = e.target.value || null;
    modeRow.querySelector(".param-hint").textContent = app.config.mod_config.mode || "保留原值";
    schedulePreview();
  });
  list.appendChild(modeRow);

  // [Bots] tri-state switches
  for (const swName of Object.keys(app.schema.mod_config.bots_switches)) {
    const swRow = document.createElement("div");
    swRow.className = "param-row param-inline";
    const curVal = app.config.mod_config.bots_switches[swName];
    swRow.innerHTML = `
      <div>
        <div class="param-label">${escapeHtml(MOD_SWITCH_LABELS[swName] || swName)}</div>
        <div class="param-desc">[Bots] ${escapeHtml(swName)} 原生配置开关</div>
      </div>
      <div class="segmented">
        <button type="button" class="seg-btn ${curVal === null ? "active" : ""}" data-v="null">保留</button>
        <button type="button" class="seg-btn ${curVal === true ? "active-ok" : ""}" data-v="true">开启</button>
        <button type="button" class="seg-btn ${curVal === false ? "active-danger" : ""}" data-v="false">关闭</button>
      </div>
    `;
    swRow.querySelectorAll(".seg-btn").forEach((btn) => {
      btn.addEventListener("click", () => {
        const raw = btn.dataset.v;
        app.config.mod_config.bots_switches[swName] = raw === "null" ? null : raw === "true";
        renderSpotAndModTab();
        schedulePreview();
      });
    });
    list.appendChild(swRow);
  }

  modCard.appendChild(list);
}

function renderProxyStatusCard() {
  const card = document.getElementById("proxyStatusCard");
  const st = app.proxyStatus;
  const compileCmd = "powershell -ExecutionPolicy Bypass -File .\\proxy\\build.ps1";
  if (!st) {
    card.innerHTML = `<div class="card-head"><h3>代理 DLL 编译状态</h3></div><p class="muted">检查中…</p>`;
    return;
  }
  const hasDll = st.dll && st.dll.exists;
  const needsBuild = st.needs_recompile;
  const badgeClass = !hasDll ? "pill-warn" : needsBuild ? "pill-warn" : "pill-ok";
  const badgeText = !hasDll ? "尚未本地编译" : needsBuild ? "源码已更新，需重编译" : "最新可用";

  card.innerHTML = `
    <div class="card-head">
      <div>
        <h3>代理 DLL 状态</h3>
        <p class="muted">自定义自动标记距离与冷却由新版 <code>proxy.c</code> 读取；若仅使用默认 175/425/500m 与 6/7.5s 冷却，原 v3.3 代理仍可直接工作。</p>
      </div>
      <span class="pill ${badgeClass}">${badgeText}</span>
    </div>
    <div class="module-callout ${needsBuild ? "callout-warn" : "callout-ok"}">
      ${hasDll ? `部署来源 <code>${escapeHtml(st.dll.path)}</code>（${fmtBytes(st.dll.size)}）。` : "仓库按规则不包含编译后的 dinput8.dll。"}
      ${st.gcc_available ? `已检测到 gcc：${escapeHtml(st.gcc_path)}` : "当前环境未检测到 MSYS2 gcc，请在安装 MSYS2 ucrt64 的环境下运行下方命令编译。"}
    </div>
    <div class="cmd-copy-row">
      <div class="cmd-box">${escapeHtml(compileCmd)}</div>
      <button type="button" class="btn btn-ghost btn-sm" id="btnCopyBuildCmd">复制命令</button>
    </div>
  `;
  card.querySelector("#btnCopyBuildCmd").addEventListener("click", () => {
    navigator.clipboard.writeText(compileCmd).then(() => toast("已复制编译命令"));
  });

  // Update deploy checkbox hint too
  const chkProxy = document.getElementById("chkCopyProxyDll");
  const hintProxy = document.getElementById("copyProxyHint");
  if (chkProxy && hintProxy) {
    chkProxy.disabled = !hasDll;
    if (!hasDll) {
      chkProxy.checked = false;
      hintProxy.textContent = "（需先编译生成 proxy/dinput8.dll）";
    } else {
      hintProxy.textContent = `（${fmtBytes(st.dll.size)}，已安装其他版本代理时默认同步）`;
    }
  }
}

/* ---------- Rendering: Presets ---------- */
function renderPresets() {
  // Quick dropdown
  const sel = document.getElementById("quickPresetSelect");
  const prevVal = sel.value;
  sel.innerHTML = app.presets
    .map((p) => `<option value="${escapeHtml(p.id)}">${p.builtin ? "[内置] " : "[自定义] "}${escapeHtml(p.name)}</option>`)
    .join("");
  if (app.presets.some((p) => p.id === prevVal)) sel.value = prevVal;

  // Full grid
  const grid = document.getElementById("presetGrid");
  grid.innerHTML = "";
  for (const preset of app.presets) {
    const card = document.createElement("div");
    card.className = "preset-card";
    card.innerHTML = `
      <div>
        <h4>
          <span>${escapeHtml(preset.name)}</span>
          <span class="pill ${preset.builtin ? "pill-info" : "pill-warn"}">${preset.builtin ? "内置" : "自定义"}</span>
        </h4>
        <p>${escapeHtml(preset.description || "无描述")}</p>
      </div>
      <div class="preset-actions">
        <button type="button" class="btn btn-secondary btn-sm btn-load">加载此预设</button>
        ${preset.builtin ? "" : `<button type="button" class="btn btn-danger btn-sm btn-del">删除</button>`}
      </div>
    `;
    card.querySelector(".btn-load").addEventListener("click", () => applyPresetById(preset.id));
    const delBtn = card.querySelector(".btn-del");
    if (delBtn) {
      delBtn.addEventListener("click", async () => {
        try {
          await api("DELETE", `/api/presets/${encodeURIComponent(preset.id)}`);
          toast(`已删除预设「${preset.name}」`, "warn");
          await refreshPresets();
        } catch (err) {
          toast(err.message, "danger");
        }
      });
    }
    grid.appendChild(card);
  }
}

function applyPresetById(id) {
  const preset = app.presets.find((p) => p.id === id);
  if (!preset) return;
  app.config = deepClone(preset.config);
  renderAllControls();
  schedulePreview();
  toast(`已套用预设「${preset.name}」`);
}

/* ---------- Rendering: Cave Map, Diff & Preview ---------- */
function renderCaveAndDiff() {
  const p = app.preview;
  const bar = document.getElementById("caveBar");
  const legend = document.getElementById("caveLegend");
  const summary = document.getElementById("caveSummaryLine");
  const diffPills = document.getElementById("diffSummaryPills");
  const diffDetail = document.getElementById("diffDetail");

  if (!p || !p.cave_map) {
    bar.innerHTML = "";
    legend.innerHTML = "";
    summary.textContent = p && !p.valid ? "当前配置校验未通过，无法生成内存分布。" : "暂无数据";
    diffPills.innerHTML = "";
    diffDetail.innerHTML = "";
    return;
  }

  const cm = p.cave_map;
  const maxGap = cm.free_gaps.reduce((acc, g) => Math.max(acc, g.size), 0);
  summary.textContent = `总容量 ${cm.size} B · 已占用 ${cm.used_bytes} B · 空闲 ${cm.free_bytes} B · 最大连续空闲块 ${maxGap} B`;

  const allSegs = [
    ...cm.allocations.map((a) => ({ ...a, free: false })),
    ...cm.free_gaps.map((g) => ({ ...g, free: true, module: "free" })),
  ].sort((a, b) => parseInt(a.start_rva, 16) - parseInt(b.start_rva, 16));

  bar.innerHTML = allSegs
    .map((s) => {
      const pct = (s.size / cm.size) * 100;
      const color = s.free ? "" : CAVE_COLORS[s.module] || "#6f8299";
      const title = s.free
        ? `空闲区 ${s.start_rva}–${s.end_rva} (${s.size} B)`
        : `${app.schema.modules[s.module]?.title || s.module}: ${s.start_rva}–${s.end_rva} (${s.size} B)`;
      return `<div class="cave-seg ${s.free ? "cave-seg-free" : ""}" style="width:${pct.toFixed(4)}%;${color ? `background:${color}` : ""}" title="${escapeHtml(title)}"></div>`;
    })
    .join("");

  const modTotals = new Map();
  for (const a of cm.allocations) {
    modTotals.set(a.module, (modTotals.get(a.module) || 0) + a.size);
  }
  legend.innerHTML =
    Array.from(modTotals.entries())
      .map(
        ([mod, bytes]) => `
        <span class="legend-item">
          <span class="legend-swatch" style="background:${CAVE_COLORS[mod] || "#6f8299"}"></span>
          <span>${escapeHtml(app.schema.modules[mod]?.title || mod)} (${bytes} B)</span>
        </span>`
      )
      .join("") +
    `<span class="legend-item"><span class="legend-swatch cave-seg-free" style="border:1px solid #394657"></span><span>空闲 (${cm.free_bytes} B)</span></span>`;

  if (p.diff) {
    const d = p.diff;
    diffPills.innerHTML = `
      <span class="pill pill-mono">未变 ${d.unchanged}</span>
      ${d.changed.length ? `<span class="pill pill-warn pill-mono">修改 ${d.changed.length}</span>` : ""}
      ${d.removed.length ? `<span class="pill pill-danger pill-mono">禁用 ${d.removed.length}</span>` : ""}
      ${d.added.length ? `<span class="pill pill-ok pill-mono">新增 ${d.added.length}</span>` : ""}
      ${d.no_ops.length ? `<span class="pill pill-info pill-mono">原版等值 ${d.no_ops.length}</span>` : ""}
    `;
    const chips = [
      ...d.changed.map((r) => `<span class="rva-chip chip-changed">改 ${escapeHtml(r)}</span>`),
      ...d.removed.map((r) => `<span class="rva-chip chip-removed">关 ${escapeHtml(r)}</span>`),
      ...d.added.map((r) => `<span class="rva-chip chip-added">增 ${escapeHtml(r)}</span>`),
    ];
    const eliteChanges = Object.entries(p.config.elite_kits).filter(([k, v]) => v !== app.schema.default_config.elite_kits[k]);
    diffDetail.innerHTML = chips.length
      ? chips.join("")
      : `<span class="muted">当前补丁表与 ${escapeHtml(app.schema.version)} ${app.schema.baseline_rows} 条标准基线逐字节一致。</span>`;
    for (const [key, value] of eliteChanges) {
      const chip = document.createElement("span");
      chip.className = "rva-chip";
      chip.textContent = `精英兵 · ${PARAM_LABELS[key] || "总开关"}：${typeof value === "boolean" ? (value ? "开" : "关") : (value === "" ? "无" : value)}`;
      diffDetail.appendChild(chip);
    }
  }
}

function renderCodePreview() {
  const el = document.getElementById("codePreview");
  if (!app.preview || !app.preview.files) {
    el.textContent = app.preview && !app.preview.valid
      ? `配置校验失败：\n${app.preview.errors.join("\n")}`
      : "暂无预览内容";
    return;
  }
  el.textContent = app.preview.files[app.activePreviewFile] ?? "";
}

/* ---------- Rendering: Game Directory Inspection & Backups ---------- */
function renderGameInspection() {
  const d = app.inspectData;
  const grid = document.getElementById("gameFilesGrid");
  const statusPill = document.getElementById("inspectStatusPill");
  const logBox = document.getElementById("patchLogSummary");
  const backupsEl = document.getElementById("backupsList");
  const backupPill = document.getElementById("backupCountPill");
  const logSel = document.getElementById("runtimeLogSelect");

  if (!d) return;
  const hasExe = d.files["BF1OFFLINE.exe"]?.exists;
  const hasBot = d.files["bf1bot.dll"]?.exists;
  statusPill.textContent = hasExe && hasBot ? "已识别游戏目录" : "部分核心文件缺失";
  statusPill.className = `pill ${hasExe && hasBot ? "pill-ok" : "pill-warn"}`;

  grid.innerHTML = Object.entries(d.files)
    .map(([name, info]) => {
      return `
        <div class="file-status-item ${info.exists ? "exists" : "missing"}">
          <span class="file-status-name">${escapeHtml(name)}</span>
          <span class="file-status-meta">${info.exists ? (info.size != null ? fmtBytes(info.size) : "目录存在") : "未找到"}</span>
        </div>`;
    })
    .join("");

  if (d.patch_log) {
    const pl = d.patch_log;
    logBox.classList.remove("hidden");
    const wd = pl.watchdog ? `applied=${pl.watchdog.applied} / total=${pl.watchdog.total}` : "未记录";
    const sh = pl.spot_hooks
      ? `${pl.spot_hooks.status || "ok"}${pl.spot_hooks.watchdog ? ` (intact ${pl.spot_hooks.watchdog.intact}/${pl.spot_hooks.watchdog.total})` : ""}`
      : "未启用";
    const sc = pl.spot_config
      ? `步${pl.spot_config.inf}m / 车${pl.spot_config.veh}m / AA${pl.spot_config.aa}m · 冷却 ${pl.spot_config.bot_cd}/${pl.spot_config.target_cd}ms`
      : "默认 v3.3";
    const ss = pl.spot_stats
      ? `总计 ${pl.spot_stats.total}（步 ${pl.spot_stats.infantry} / 车 ${pl.spot_stats.vehicle} / AA ${pl.spot_stats.aa}）`
      : "暂无采样";
    logBox.innerHTML = `
      <div><strong>最新代理日志（PID ${escapeHtml(pl.pid ?? "?")} · ${escapeHtml(pl.version || "build " + (pl.build ?? "?"))}）</strong></div>
      <div>Watchdog：<code>${escapeHtml(wd)}</code> · 还原告警：<code>${pl.reverted.length}</code></div>
      <div>标记钩子：<code>${escapeHtml(sh)}</code> · 引擎：<code>${escapeHtml(pl.spot_engine || "—")}</code></div>
      <div>生效参数：<code>${escapeHtml(sc)}</code></div>
      <div>最新标记统计：<code>${escapeHtml(ss)}</code></div>
    `;
  } else {
    logBox.classList.add("hidden");
  }

  backupPill.textContent = `${d.backups.length} 份`;
  if (!d.backups.length) {
    backupsEl.innerHTML = `<div class="empty-state">尚无历史备份，首次安全部署时将自动创建。</div>`;
  } else {
    backupsEl.innerHTML = "";
    for (const bk of d.backups) {
      const row = document.createElement("div");
      row.className = "backup-row";
      row.innerHTML = `
        <div>
          <div class="backup-id">${escapeHtml(bk.id)}</div>
          <div class="backup-files">备份文件：${escapeHtml(bk.files.join(", ") || "（新建前为空）")}</div>
        </div>
        <button type="button" class="btn btn-outline-warn btn-sm">回滚到此版本</button>
      `;
      row.querySelector("button").addEventListener("click", async () => {
        try {
          const res = await api("POST", "/api/game-dir/rollback", {
            game_dir: d.game_dir,
            backup_id: bk.id,
          });
          toast(`已回滚至备份 ${res.backup_id}`);
          await inspectGameDir(d.game_dir);
        } catch (err) {
          toast(err.message, "danger");
        }
      });
      backupsEl.appendChild(row);
    }
  }

  // Runtime logs dropdown
  if (d.runtime_logs && d.runtime_logs.length) {
    logSel.innerHTML = d.runtime_logs
      .map(
        (l) =>
          `<option value="${escapeHtml(l.path)}">${escapeHtml(l.name)} (${fmtBytes(l.size)})</option>`
      )
      .join("");
  } else {
    logSel.innerHTML = `<option value="">（未在 reports/ 下发现 runtime_*.log）</option>`;
  }
}

function renderLogVerification(res) {
  const box = document.getElementById("logVerifyResult");
  const grid = document.getElementById("logKpiGrid");
  const raw = document.getElementById("logRawReport");
  box.classList.remove("hidden");

  const m = res.metrics || {};
  const ev = m.events || {};
  const mv = m.movement || {};
  const ss = res.spot_stats;
  const kpis = [
    {
      label: "活动窗口",
      value: m.active_minutes != null ? `${m.active_minutes.toFixed(2)} min` : "—",
      sub: `人机数: ${(m.effective_bots || []).join(", ") || "未记录"}`,
    },
    {
      label: "手雷准备 / 投掷",
      value: `${ev.grenade_prepare?.count ?? 0} / ${ev.grenade_native_throw_input?.count ?? 0}`,
      sub: ev.grenade_prepare?.per_minute != null ? `${ev.grenade_prepare.per_minute.toFixed(1)}/min` : "—",
    },
    {
      label: "医疗 / 弹药投放",
      value: `${ev.heal?.count ?? 0} / ${ev.ammo?.count ?? 0}`,
      sub: `救人: ${ev.revive?.count ?? 0}`,
    },
    {
      label: "载具补位 / 自动上车",
      value: `${ev.vehicle_crew_plan?.count ?? 0} / ${m.autoboard_confirmed ?? 0}`,
      sub: `迫击炮部署: ${m.telemetry?.mortar_deploy_begin ?? 0}`,
    },
    {
      label: "卡死次数 / 中位耗时",
      value: `${mv.stalls ?? 0}`,
      sub: mv.stall_median_seconds != null ? `中位 ${mv.stall_median_seconds.toFixed(2)} s` : "无卡死记录",
    },
    {
      label: "v3.4 翻越接受 / 绕路",
      value: mv.vault ? `${mv.vault.accepted ?? 0} / ${mv.vault.detours ?? 0}` : "—",
      sub: mv.vault
        ? `${mv.vault.vault_ratio != null ? `翻越占 ${(mv.vault.vault_ratio * 100).toFixed(1)}% · ` : ""}${mv.vault.candidate_to_accept?.median_seconds != null ? `候选→接受中位 ${(mv.vault.candidate_to_accept.median_seconds * 1000).toFixed(0)} ms` : `候选 ${mv.vault.candidates ?? 0}`}`
        : "无翻越统计",
    },
    {
      label: "原生标记（spot_stats）",
      value: ss ? `${ss.total}` : "—",
      sub: ss ? `步${ss.infantry} / 车${ss.vehicle} / AA${ss.aa}` : "同 PID 未见标记统计",
    },
  ];
  for (const [i, round] of (m.deployment?.air_assault || []).entries()) {
    kpis.push({
      label: `空中突击 · ${round.map} · 第 ${i + 1} 次加载`,
      value: round.peak_points == null ? "未记录载具部署点" : `载具部署点峰值 ${round.peak_points}`,
      sub: `${round.navigation_missing ? "空战导航不可用" : "已读取空战导航"} · 等待队伍出生点 ${round.wait_events} 次`,
    });
  }
  grid.innerHTML = kpis
    .map(
      (k) => `
      <div class="kpi-card">
        <div class="kpi-label">${escapeHtml(k.label)}</div>
        <div class="kpi-value">${escapeHtml(k.value)}</div>
        <div class="kpi-sub">${escapeHtml(k.sub)}</div>
      </div>`
    )
    .join("");
  raw.textContent = res.report || "";
}

function renderAllControls() {
  renderWeaponMatrix();
  renderAllModuleGrids();
  renderWeaponExtensions();
  renderSpotAndModTab();
  renderNavBadges();
}

/* ---------- App Diagnostics Log Viewer ---------- */
async function refreshAppLogs() {
  const params = new URLSearchParams();
  const level = document.getElementById("logFilterLevel")?.value || "ALL";
  const category = document.getElementById("logFilterCategory")?.value || "";
  const reqId = (document.getElementById("logFilterReqId")?.value || "").trim();
  const q = (document.getElementById("logFilterQuery")?.value || "").trim();
  params.set("level", level);
  params.set("limit", "150");
  if (category) params.set("error_category", category);
  if (reqId) params.set("request_id", reqId);
  if (q) params.set("q", q);

  try {
    const data = await api("GET", `/api/app-logs?${params.toString()}`);
    app.appLogs = data;
    renderAppLogs();
  } catch (err) {
    toast(err.message, "danger");
  }
}

function renderAppLogs() {
  const d = app.appLogs;
  if (!d) return;
  const counts = d.counts || {};
  const errCount = counts.ERROR || 0;
  const warnCount = counts.WARNING || 0;
  const badge = document.getElementById("navBadgeLogs");
  if (badge) {
    badge.textContent = errCount > 0 ? `${errCount} 错` : warnCount > 0 ? `${warnCount} 警` : `${counts.total || 0} 条`;
  }

  document.getElementById("appLogSessionMeta").textContent =
    `日志目录：${d.log_dir_name}/ · 当前会话：${d.session_id} · 共记录 ${counts.total || 0} 条事件`;

  document.getElementById("appLogCountPills").innerHTML = `
    <span class="pill pill-mono">总计 ${counts.total || 0}</span>
    <span class="pill pill-ok pill-mono">INFO ${counts.INFO || 0}</span>
    <span class="pill ${warnCount ? "pill-warn" : "pill-neutral"} pill-mono">WARN ${warnCount}</span>
    <span class="pill ${errCount ? "pill-danger" : "pill-neutral"} pill-mono">ERR ${errCount}</span>
  `;

  const filesEl = document.getElementById("appLogFilesGrid");
  if (!d.files || !d.files.length) {
    filesEl.innerHTML = `<div class="empty-state">尚未产生持久化日志文件。</div>`;
  } else {
    filesEl.innerHTML = d.files
      .map(
        (f) => `
        <div class="file-status-item exists">
          <span class="file-status-name">${escapeHtml(f.name)}</span>
          <span class="file-status-meta">${fmtBytes(f.size)}</span>
        </div>`
      )
      .join("");
  }

  const listEl = document.getElementById("appLogEventsList");
  if (!d.events || !d.events.length) {
    listEl.innerHTML = `<div class="empty-state">当前筛选条件下无匹配日志事件。</div>`;
    return;
  }

  const envelopeKeys = new Set(["timestamp", "level", "session_id", "request_id", "event_id", "component", "event", "message"]);
  listEl.innerHTML = "";
  for (const ev of d.events) {
    const item = document.createElement("div");
    item.className = `app-log-item lvl-${ev.level}`;
    const lvlPill = ev.level === "ERROR" ? "pill-danger" : ev.level === "WARNING" ? "pill-warn" : ev.level === "INFO" ? "pill-ok" : "pill-info";
    const metaParts = [];
    if (ev.stage) metaParts.push(`阶段: <code>${escapeHtml(ev.stage)}</code>`);
    if (ev.error_category) metaParts.push(`根因分类: <code>${escapeHtml(ev.error_category)}</code>`);
    if (ev.duration_ms != null) metaParts.push(`耗时: <code>${ev.duration_ms} ms</code>`);
    if (ev.root_cause) metaParts.push(`根因: <strong>${escapeHtml(ev.root_cause)}</strong>`);

    const extras = {};
    for (const [k, v] of Object.entries(ev)) {
      if (!envelopeKeys.has(k)) extras[k] = v;
    }
    const hasExtras = Object.keys(extras).length > 0;

    item.innerHTML = `
      <div class="app-log-row">
        <span class="app-log-time">${escapeHtml(ev.timestamp.replace("T", " ").replace("Z", " UTC"))}</span>
        <span class="pill ${lvlPill} pill-mono">${escapeHtml(ev.level)}</span>
        <span class="app-log-event">${escapeHtml(ev.component)}.${escapeHtml(ev.event)}</span>
        <span class="app-log-msg">${escapeHtml(ev.message)}</span>
        ${ev.request_id ? `<button type="button" class="req-chip" title="点击按此 request_id 追踪整条请求链路">${escapeHtml(ev.request_id)}</button>` : ""}
      </div>
      ${metaParts.length ? `<div class="app-log-meta">${metaParts.join(" · ")}</div>` : ""}
      ${hasExtras ? `<details class="app-log-details"><summary>展开结构化诊断详情</summary><pre class="app-log-json">${escapeHtml(JSON.stringify(extras, null, 2))}</pre></details>` : ""}
    `;
    const reqBtn = item.querySelector(".req-chip");
    if (reqBtn) {
      reqBtn.addEventListener("click", () => {
        document.getElementById("logFilterReqId").value = ev.request_id;
        refreshAppLogs();
      });
    }
    listEl.appendChild(item);
  }
}

/* ---------- Actions & API Flows ---------- */
async function refreshPresets() {
  const data = await api("GET", "/api/presets");
  app.presets = data.presets || [];
  renderPresets();
}

async function inspectGameDir(dir) {
  if (!dir || !dir.trim()) {
    toast("请先输入游戏根目录路径", "warn");
    return;
  }
  try {
    const data = await api("POST", "/api/game-dir/inspect", { game_dir: dir.trim() });
    app.gameDir = data.game_dir;
    document.getElementById("gameDirInput").value = data.game_dir;
    app.inspectData = data;
    const proxy = document.getElementById("chkCopyProxyDll");
    if (!proxy.dataset.userChoice && !proxy.disabled) proxy.checked = data.proxy_update_available;
    renderGameInspection();
    toast("游戏目录扫描完成");
  } catch (err) {
    toast(err.message, "danger");
  }
}

async function saveToRepo() {
  try {
    const res = await api("POST", "/api/save-repo", { config: app.config });
    app.savedSignature = JSON.stringify(app.config);
    updateDirtyIndicator();
    document.getElementById("configSourceBadge").textContent = "来源: patches/";
    toast(`已保存到仓库 patches/（共 ${res.row_count} 条补丁 + 标记及 tweaks 配置）`);
  } catch (err) {
    toast(err.message, "danger");
  }
}

async function deployToGame() {
  const dir = document.getElementById("gameDirInput").value.trim();
  if (!dir) {
    switchTab("deploy");
    document.getElementById("gameDirInput").focus();
    toast("请先填写目标游戏根目录后再部署", "warn");
    return;
  }
  try {
    const proxy = document.getElementById("chkCopyProxyDll");
    const res = await api("POST", "/api/game-dir/deploy", {
      config: app.config,
      game_dir: dir,
      write_mod_config: document.getElementById("chkWriteModConfig").checked,
      copy_proxy_dll: proxy.dataset.userChoice ? proxy.checked : undefined,
    });
    toast(`部署成功！已写入 ${res.written.join(", ")}（备份 ID: ${res.backup_id}）`);
    await inspectGameDir(res.game_dir);
  } catch (err) {
    toast(err.message, "danger");
  }
}

function bindEvents() {
  const conquestInput = document.getElementById("conquestTarget");
  const conquestStatus = document.getElementById("conquestStatus");
  const conquestForm = document.getElementById("conquestForm");
  const submitScore = conquestForm.querySelector("button");
  submitScore.disabled = true;
  api("GET", "/api/conquest-target").then(({target}) => {
    if (!conquestInput.value) conquestInput.value = target;
  }).catch(err => { conquestStatus.textContent = err.message; })
    .finally(() => { submitScore.disabled = false; });
  conquestForm.addEventListener("submit", async event => {
    event.preventDefault();
    submitScore.disabled = true;
    try {
      const {target} = await api("POST", "/api/conquest-target", {target: conquestInput.valueAsNumber});
      conquestStatus.textContent = `已保存 ${target} 分。下次在 Frosty 导出时使用。`;
    } catch (err) {
      conquestStatus.textContent = err.message;
    } finally {
      submitScore.disabled = false;
    }
  });
  // Sidebar navigation
  document.querySelectorAll(".nav-item").forEach((btn) => {
    btn.addEventListener("click", () => switchTab(btn.dataset.tab));
  });

  // Top bar actions
  document.getElementById("btnApplyPreset").addEventListener("click", () => {
    applyPresetById(document.getElementById("quickPresetSelect").value);
  });
  document.getElementById("btnResetDefault").addEventListener("click", () => {
    app.config = deepClone(app.schema.default_config);
    renderAllControls();
    schedulePreview();
    toast(`已恢复 ${app.schema.version} 默认配置`);
  });
  document.getElementById("btnSaveRepo").addEventListener("click", saveToRepo);
  document.getElementById("btnSaveRepoSecondary").addEventListener("click", saveToRepo);
  document.getElementById("btnQuickDeploy").addEventListener("click", () => {
    if (document.getElementById("gameDirInput").value.trim()) {
      switchTab("deploy");
      deployToGame();
    } else {
      switchTab("deploy");
      document.getElementById("gameDirInput").focus();
      toast("请在下方输入游戏根目录并确认选项后部署", "warn");
    }
  });

  const launch = document.getElementById("btnLaunchGame");
  const launchOriginal = document.getElementById("btnLaunchOriginal");
  async function launchGame(originalResources) {
    if (!app.gameDir || document.getElementById("gameDirInput").value.trim() !== app.gameDir) {
      switchTab("deploy");
      document.getElementById("gameDirInput").focus();
      toast("请先扫描要启动的游戏目录", "warn");
      return;
    }
    launch.disabled = launchOriginal.disabled = true;
    try {
      const {profile} = await api("POST", "/api/game/launch", {
        game_dir: app.gameDir, original_resources: originalResources,
      });
      toast(profile ? `已请求使用 ${profile} 启动离线游戏` : "已请求按原方式启动离线游戏");
    } catch (err) {
      toast(err.message, "danger");
    } finally {
      launch.disabled = launchOriginal.disabled = false;
    }
  }
  launch.addEventListener("click", () => launchGame(false));
  launchOriginal.addEventListener("click", () => launchGame(true));

  // Quick weapon toolbar buttons
  document.getElementById("btnToggleBanMortar").addEventListener("click", () => {
    const mortar = app.config.modules.mortar_nerf;
    const wasOff = mortar.enabled && (!app.config.mortar_enabled || mortar.team_limit === 0);
    mortar.enabled = true;
    app.config.mortar_enabled = wasOff;
    if (wasOff && mortar.team_limit === 0) mortar.team_limit = 1;
    renderAllModuleGrids();
    schedulePreview();
  });

  document.getElementById("btnToggleHeavyMg").addEventListener("click", () => {
    const fw = app.config.modules.fixed_weapons;
    fw.enabled = true;
    fw.allow_heavy_mg = !fw.allow_heavy_mg;
    renderAllModuleGrids();
    schedulePreview();
    toast(fw.allow_heavy_mg ? "已允许人机使用定点重机枪" : "已禁用定点重机枪（保留 AA 与野战炮）");
  });

  // Save custom preset
  const form = document.getElementById("savePresetForm");
  document.getElementById("btnOpenSavePreset").addEventListener("click", () => {
    form.classList.toggle("hidden");
    if (!form.classList.contains("hidden")) {
      document.getElementById("presetNameInput").focus();
    }
  });
  document.getElementById("btnCancelSavePreset").addEventListener("click", () => {
    form.classList.add("hidden");
  });
  document.getElementById("btnConfirmSavePreset").addEventListener("click", async () => {
    const name = document.getElementById("presetNameInput").value.trim();
    const desc = document.getElementById("presetDescInput").value.trim();
    if (!name) {
      toast("请输入预设名称", "warn");
      return;
    }
    try {
      const saved = await api("POST", "/api/presets", { name, description: desc, config: app.config });
      document.getElementById("presetNameInput").value = "";
      document.getElementById("presetDescInput").value = "";
      form.classList.add("hidden");
      await refreshPresets();
      document.getElementById("quickPresetSelect").value = saved.id;
      toast(`已保存自定义预设「${saved.name}」`);
    } catch (err) {
      toast(err.message, "danger");
    }
  });

  // Preview file tabs
  document.querySelectorAll(".code-tab").forEach((btn) => {
    btn.addEventListener("click", () => {
      app.activePreviewFile = btn.dataset.file;
      document.querySelectorAll(".code-tab").forEach((b) => b.classList.remove("active"));
      btn.classList.add("active");
      renderCodePreview();
    });
  });
  document.getElementById("btnCopyPreview").addEventListener("click", () => {
    const text = document.getElementById("codePreview").textContent;
    navigator.clipboard.writeText(text).then(() => toast(`已复制 ${app.activePreviewFile}`));
  });

  // Game dir actions
  document.getElementById("btnInspectDir").addEventListener("click", () => {
    inspectGameDir(document.getElementById("gameDirInput").value);
  });
  document.getElementById("btnLoadFromGame").addEventListener("click", async () => {
    const dir = document.getElementById("gameDirInput").value.trim();
    if (!dir) {
      toast("请先输入游戏根目录", "warn");
      return;
    }
    try {
      const res = await api("POST", "/api/game-dir/load", { game_dir: dir });
      app.config = res.config;
      renderAllControls();
      schedulePreview();
      toast("已从游戏目录载入当前生效配置");
    } catch (err) {
      toast(err.message, "danger");
    }
  });
  document.getElementById("btnDeployGame").addEventListener("click", deployToGame);
  document.getElementById("chkCopyProxyDll").addEventListener("change", event => {
    event.target.dataset.userChoice = "1";
  });

  // Runtime log verify
  document.getElementById("btnVerifyLog").addEventListener("click", async () => {
    const manual = document.getElementById("manualLogPathInput").value.trim();
    const selected = document.getElementById("runtimeLogSelect").value.trim();
    const gameDir = document.getElementById("gameDirInput").value.trim();
    const payload = {};
    if (manual || selected) payload.log_path = manual || selected;
    if (gameDir) payload.game_dir = gameDir;
    if (!payload.log_path && !payload.game_dir) {
      toast("请先扫描游戏目录或指定一份 runtime_*.log 路径", "warn");
      return;
    }
    try {
      const res = await api("POST", "/api/logs/verify", payload);
      renderLogVerification(res);
      toast(`已完成日志验收（PID ${res.pid ?? "?"}）`);
    } catch (err) {
      toast(err.message, "danger");
    }
  });

  // App diagnostics logs panel
  document.getElementById("btnRefreshAppLogs").addEventListener("click", refreshAppLogs);
  document.getElementById("btnApplyLogFilter").addEventListener("click", refreshAppLogs);
  document.getElementById("btnClearLogFilter").addEventListener("click", () => {
    document.getElementById("logFilterLevel").value = "ALL";
    document.getElementById("logFilterCategory").value = "";
    document.getElementById("logFilterReqId").value = "";
    document.getElementById("logFilterQuery").value = "";
    refreshAppLogs();
  });
  document.getElementById("logFilterLevel").addEventListener("change", refreshAppLogs);
  document.getElementById("logFilterCategory").addEventListener("change", refreshAppLogs);
  document.getElementById("btnCopyDiagReport").addEventListener("click", async () => {
    try {
      const rep = await api("GET", "/api/app-logs/export");
      await navigator.clipboard.writeText(rep.text || "");
      toast(`已复制脱敏诊断报告（含 ${rep.summary?.included ?? 0} 条事件）`);
    } catch (err) {
      toast(err.message, "danger");
    }
  });
  document.getElementById("btnDownloadDiagReport").addEventListener("click", async () => {
    try {
      const rep = await api("GET", "/api/app-logs/export");
      const blob = new Blob([rep.text || ""], { type: "text/plain;charset=utf-8" });
      const url = URL.createObjectURL(blob);
      const a = document.createElement("a");
      a.href = url;
      a.download = rep.filename || "bf1bot_gui_diagnostics.txt";
      document.body.appendChild(a);
      a.click();
      a.remove();
      URL.revokeObjectURL(url);
      toast(`已下载脱敏诊断报告 ${a.download}`);
    } catch (err) {
      toast(err.message, "danger");
    }
  });

  // Capture uncaught client errors into bf1bot_logs/
  window.addEventListener("error", (ev) => {
    reportClientError({
      kind: "window_error",
      message: ev.message || "Uncaught script error",
      source: ev.filename || "",
      line: ev.lineno || 0,
      col: ev.colno || 0,
      stack: ev.error?.stack ? String(ev.error.stack).slice(0, 2000) : "",
    });
  });
  window.addEventListener("unhandledrejection", (ev) => {
    const reason = ev.reason;
    reportClientError({
      kind: "unhandled_rejection",
      message: reason instanceof Error ? reason.message : String(reason || "Unhandled promise rejection"),
      stack: reason instanceof Error && reason.stack ? String(reason.stack).slice(0, 2000) : "",
    });
  });
}

async function init() {
  bindEvents();
  try {
    const [schema, state, presetsData, proxyStatus] = await Promise.all([
      api("GET", "/api/schema"),
      api("GET", "/api/state"),
      api("GET", "/api/presets"),
      api("POST", "/api/proxy/status"),
    ]);
    app.schema = schema;
    app.config = state.config;
    app.savedSignature = JSON.stringify(state.config);
    app.presets = presetsData.presets || [];
    app.proxyStatus = proxyStatus;

    document.title = `BF1BOT AI 战术配置台 · ${schema.release}`;
    document.getElementById("brandSub").textContent =
      `BF1BOT v0.3 · ${schema.release}（${schema.baseline_rows} 条热补丁 + 原生标记）`;
    document.getElementById("configSourceBadge").textContent =
      state.config_source === "repo" ? "来源: patches/" : "来源: 内置基线";

    if (state.load_error) {
      toast(`读取仓库配置异常，已回退基线：${state.load_error}`, "warn");
    }
    if (state.game_dir) {
      app.gameDir = state.game_dir;
      document.getElementById("gameDirInput").value = state.game_dir;
    }

    renderPresets();
    renderAllControls();
    await runPreview();
    refreshAppLogs().catch(() => {});

    if (state.game_dir) {
      inspectGameDir(state.game_dir).catch(() => {});
    }
  } catch (err) {
    showGlobalBanner([`初始化失败：${err.message}`]);
  }
}

document.addEventListener("DOMContentLoaded", init);
