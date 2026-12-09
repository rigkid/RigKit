/**
 * rigWebUi — tiny zero-dependency web UI for RigWorks documents.
 *
 * Speaks rig.ui.panel, rig.ui.group, rig.ui.control, rig.ui.action from either:
 *   - a raw RigWorks JSON document ({ entities: [...] }, e.g. ESP32 /api/state)
 *   - a pre-parsed Viewer/Player state ({ panels, groups, controls, actions })
 *
 * Optional built-in CSS themes: "dark" (default), "light", "imgui", "amber".
 * Override any --rui-* CSS variable on :root or a container for custom themes.
 */

export const THEMES = ["dark", "light", "imgui", "amber"];

/**
 * Apply a built-in CSS theme ("dark" | "light" | "imgui" | "amber") or clear it.
 * Defaults to document.documentElement when targetEl is omitted.
 */
export function setTheme(theme, targetEl) {
	const elTarget = targetEl || (typeof document !== "undefined" ? document.documentElement : null);
	if (!elTarget) return;
	if (!theme) elTarget.removeAttribute("data-rui-theme");
	else elTarget.setAttribute("data-rui-theme", String(theme));
}

const clamp01 = (x) => Math.max(0, Math.min(1, Number(x) || 0));

export function rgbaToHex(rgba) {
	const r = Math.round(clamp01(rgba?.[0] ?? 1) * 255).toString(16).padStart(2, "0");
	const g = Math.round(clamp01(rgba?.[1] ?? 1) * 255).toString(16).padStart(2, "0");
	const b = Math.round(clamp01(rgba?.[2] ?? 1) * 255).toString(16).padStart(2, "0");
	return `#${r}${g}${b}`;
}

export function hexToRgba(hex, alpha = 1) {
	const raw = String(hex || "").trim();
	const m3 = /^#?([0-9a-f]{3})$/i.exec(raw);
	const m6 = /^#?([0-9a-f]{6})$/i.exec(raw);
	if (!m3 && !m6) return null;
	const full = m6 ? m6[1] : m3[1].replace(/(.)/g, "$1$1");
	const n = parseInt(full, 16);
	return [((n >> 16) & 255) / 255, ((n >> 8) & 255) / 255, (n & 255) / 255, clamp01(alpha)];
}

export function parseNumberInput(text, { min, max, isInt = false } = {}) {
	const raw = String(text ?? "").trim().replace(",", ".");
	if (!raw) return null;
	let v = Number(raw);
	if (!Number.isFinite(v)) return null;
	if (isInt) v = Math.round(v);
	if (min != null && v < min) v = min;
	if (max != null && v > max) v = max;
	return v;
}

function fmtNum(v, step, isInt = false) {
	const n = Number(v);
	if (!Number.isFinite(n)) return "0";
	if (isInt) return String(Math.round(n));
	const decimals = step && step < 1 ? Math.min(3, Math.ceil(-Math.log10(step))) : 2;
	return Number.isInteger(n) && (!step || step >= 1) ? String(n) : n.toFixed(decimals);
}

/**
 * Normalize either a raw RigWorks JSON document or a parsed Viewer/Player object
 * into { panels, groups, controls, actions }.
 */
export function extractRigUi(source) {
	if (!source) return { panels: [], groups: [], controls: [], actions: [] };
	if (Array.isArray(source.panels)) {
		return {
			panels: source.panels || [],
			groups: source.groups || [],
			controls: source.controls || [],
			actions: source.actions || [],
		};
	}
	const entities = Array.isArray(source.entities) ? source.entities : [];
	const panels = [];
	const groups = [];
	const controls = [];
	const actions = [];
	for (const e of entities) {
		const c = e?.components || {};
		const name = c["rig.meta.named"]?.name || e.id;
		if (c["rig.ui.panel"]) {
			const p = c["rig.ui.panel"];
			panels.push({
				id: e.id,
				name,
				role: p.role || "",
				surface: p.surface || "tool",
				order: p.order ?? 0,
				visible: p.visible !== false,
				preferredWidth: p.preferredWidth ?? null,
				preferredHeight: p.preferredHeight ?? null,
			});
		}
		if (c["rig.ui.group"]) {
			const g = c["rig.ui.group"];
			groups.push({
				id: e.id,
				name,
				panel: g.panel || "",
				parent: g.parent || null,
				order: g.order ?? 0,
				orientation: g.orientation || "vertical",
				collapsed: !!g.collapsed,
			});
		}
		if (c["rig.ui.control"]) {
			const k = c["rig.ui.control"];
			controls.push({
				id: e.id,
				name,
				panel: k.panel || "",
				group: k.group || null,
				order: k.order ?? 0,
				target: k.target || "",
				propertyKey: k.propertyKey || "",
				type: k.type || "float",
				min: k.min ?? null,
				max: k.max ?? null,
				step: k.step ?? null,
				options: Array.isArray(k.options) ? k.options : [],
				enabled: k.enabled !== false,
				readOnly: !!k.readOnly,
				widget: k.widget || "auto",
			});
		}
		if (c["rig.ui.action"]) {
			const a = c["rig.ui.action"];
			actions.push({
				id: e.id,
				name,
				panel: a.panel || "",
				group: a.group || null,
				order: a.order ?? 0,
				actionId: a.actionId || "",
				enabled: a.enabled !== false,
			});
		}
	}
	return { panels, groups, controls, actions };
}

function fieldOwner(entity, propertyKey) {
	const comps = entity?.components || {};
	for (const comp of Object.values(comps)) {
		if (comp && typeof comp === "object" && Object.prototype.hasOwnProperty.call(comp, propertyKey)) {
			return comp;
		}
	}
	return null;
}

/**
 * Adapter for a raw RigWorks JSON document (e.g. ESP32 /api/state).
 * Reads/writes properties directly on the matching component and invokes onCommit/onAction.
 */
export function createDocumentAdapter(getDoc, { onCommit, onAction, supportedActions } = {}) {
	const byId = (id) => {
		const doc = getDoc();
		return (doc?.entities || []).find((e) => e.id === id) || null;
	};
	return {
		get(targetId, propertyKey) {
			const ent = byId(targetId);
			const owner = fieldOwner(ent, propertyKey);
			return owner ? owner[propertyKey] : undefined;
		},
		set(targetId, propertyKey, value) {
			const doc = getDoc();
			const ent = byId(targetId);
			const owner = fieldOwner(ent, propertyKey);
			if (!owner) return false;
			owner[propertyKey] = value;
			if (onCommit) onCommit(doc, targetId, propertyKey, value);
			return true;
		},
		action(actionId) {
			if (onAction) return onAction(actionId);
			return false;
		},
		hasAction: supportedActions ? (id) => supportedActions.has(id) : undefined,
	};
}

function el(tag, className, text) {
	const node = document.createElement(tag);
	if (className) node.className = className;
	if (text !== undefined) node.textContent = text;
	return node;
}

function makeContainerApi(parentEl) {
	const api = {
		el: parentEl,

		group(title, opts = {}) {
			const g = el("div", "rui-group");
			if (opts.orientation === "horizontal") g.classList.add("is-horizontal");
			if (opts.collapsed) g.classList.add("is-collapsed");
			if (title) {
				const hd = el("button", "rui-group-hd");
				hd.type = "button";
				hd.append(el("span", "", title), el("span", "rui-caret", "▾"));
				hd.addEventListener("click", () => g.classList.toggle("is-collapsed"));
				g.append(hd);
			}
			const body = el("div", "rui-group-body");
			g.append(body);
			parentEl.append(g);
			return makeContainerApi(body);
		},

		slider(label, { value = 0, min = 0, max = 1, step, isInt = false, disabled = false, onInput, onChange } = {}) {
			const lo = min ?? 0;
			const hi = max ?? Math.max(lo + 1, Number(value) || 1);
			const st = step ?? (isInt ? 1 : (hi - lo) / 100);
			let cur = Number.isFinite(Number(value)) ? Number(value) : lo;

			const row = el("div", "rui-ctrl");
			const hd = el("div", "rui-ctrl-hd");
			const numInp = el("input", "rui-ctrl-num");
			numInp.type = "text";
			numInp.inputMode = isInt ? "numeric" : "decimal";
			numInp.value = fmtNum(cur, st, isInt);
			numInp.disabled = !!disabled;
			numInp.setAttribute("aria-label", `${label} value`);
			hd.append(el("span", "rui-ctrl-label", label), numInp);

			const range = el("input", "rui-slider");
			range.type = "range";
			range.min = String(lo);
			range.max = String(hi);
			range.step = String(st);
			range.value = String(cur);
			range.disabled = !!disabled;

			const applyVal = (v, fire) => {
				cur = v;
				range.value = String(Math.max(lo, Math.min(hi, v)));
				numInp.value = fmtNum(v, st, isInt);
				if (fire === "input" && onInput) onInput(v);
				if (fire === "change") {
					if (onInput) onInput(v);
					if (onChange) onChange(v);
				}
			};

			range.addEventListener("input", () => applyVal(Number(range.value), "input"));
			range.addEventListener("change", () => applyVal(Number(range.value), "change"));
			// ImGui habit: Ctrl+click or double-click slider to type an exact value
			range.addEventListener("dblclick", () => {
				if (disabled) return;
				numInp.focus();
				numInp.select();
			});
			range.addEventListener("pointerdown", (e) => {
				if ((e.ctrlKey || e.metaKey) && !disabled) {
					e.preventDefault();
					numInp.focus();
					numInp.select();
				}
			});

			const commitNum = () => {
				const parsed = parseNumberInput(numInp.value, { min: lo, max: hi, isInt });
				if (parsed === null) {
					numInp.value = fmtNum(cur, st, isInt);
					return;
				}
				applyVal(parsed, "change");
			};
			numInp.addEventListener("focus", () => numInp.select());
			numInp.addEventListener("blur", commitNum);
			numInp.addEventListener("keydown", (e) => {
				if (e.key === "Enter") {
					commitNum();
					numInp.blur();
				} else if (e.key === "Escape") {
					numInp.value = fmtNum(cur, st, isInt);
					numInp.blur();
				} else if (e.key === "ArrowUp" || e.key === "ArrowDown") {
					e.preventDefault();
					const mult = e.shiftKey ? 10 : e.altKey ? 0.1 : 1;
					const delta = (e.key === "ArrowUp" ? 1 : -1) * st * mult;
					const base = parseNumberInput(numInp.value, { isInt }) ?? cur;
					const next = parseNumberInput(String(base + delta), { min: lo, max: hi, isInt });
					if (next !== null) applyVal(next, "change");
				}
			});

			row.append(hd, range);
			parentEl.append(row);
			return {
				el: row,
				sync(v) {
					if (v === undefined || document.activeElement === numInp || document.activeElement === range) return;
					cur = Number(v);
					range.value = String(Math.max(lo, Math.min(hi, cur)));
					numInp.value = fmtNum(cur, st, isInt);
				},
			};
		},

		number(label, { value = 0, min, max, step, isInt = false, disabled = false, onChange } = {}) {
			const row = el("div", "rui-ctrl");
			const hd = el("div", "rui-ctrl-hd");
			hd.append(el("span", "rui-ctrl-label", label));
			const inp = el("input", "rui-input");
			inp.type = "number";
			inp.value = value ?? "";
			if (min != null) inp.min = String(min);
			if (max != null) inp.max = String(max);
			if (step != null) inp.step = String(step);
			inp.disabled = !!disabled;
			inp.addEventListener("change", () => {
				const parsed = parseNumberInput(inp.value, { min, max, isInt });
				if (parsed !== null && onChange) onChange(parsed);
			});
			row.append(hd, inp);
			parentEl.append(row);
			return {
				el: row,
				sync(v) {
					if (document.activeElement === inp || v === undefined) return;
					inp.value = String(v);
				},
			};
		},

		toggle(label, { value = false, disabled = false, onChange } = {}) {
			const row = el("label", "rui-toggle-row");
			const inp = el("input", "rui-switch");
			inp.type = "checkbox";
			inp.checked = !!value;
			inp.disabled = !!disabled;
			inp.addEventListener("change", () => {
				if (onChange) onChange(inp.checked);
			});
			row.append(el("span", "rui-ctrl-label", label), inp);
			parentEl.append(row);
			return {
				el: row,
				sync(v) {
					if (v !== undefined) inp.checked = !!v;
				},
			};
		},

		choice(label, { value = "", options = [], disabled = false, onChange } = {}) {
			const row = el("div", "rui-ctrl");
			const hd = el("div", "rui-ctrl-hd");
			const valSpan = el("span", "rui-ctrl-val", String(value ?? ""));
			hd.append(el("span", "rui-ctrl-label", label), valSpan);
			row.append(hd);

			if (options.length > 0 && options.length <= 4) {
				const seg = el("div", "rui-seg");
				const buttons = [];
				const setActive = (v) => {
					valSpan.textContent = String(v ?? "");
					for (const b of buttons) b.classList.toggle("is-active", b.dataset.val === String(v));
				};
				for (const opt of options) {
					const b = el("button", "", String(opt));
					b.type = "button";
					b.dataset.val = String(opt);
					b.disabled = !!disabled;
					b.classList.toggle("is-active", String(opt) === String(value));
					b.addEventListener("click", () => {
						setActive(opt);
						if (onChange) onChange(opt);
					});
					buttons.push(b);
					seg.append(b);
				}
				row.append(seg);
				parentEl.append(row);
				return { el: row, sync: (v) => v !== undefined && setActive(v) };
			}

			const sel = el("select", "rui-select");
			sel.disabled = !!disabled;
			for (const opt of options) {
				const o = el("option", "", String(opt));
				o.value = String(opt);
				if (String(opt) === String(value)) o.selected = true;
				sel.append(o);
			}
			sel.addEventListener("change", () => {
				valSpan.textContent = sel.value;
				if (onChange) onChange(sel.value);
			});
			row.append(sel);
			parentEl.append(row);
			return {
				el: row,
				sync(v) {
					if (document.activeElement === sel || v === undefined) return;
					sel.value = String(v);
					valSpan.textContent = String(v);
				},
			};
		},

		color(label, { value = [1, 1, 1, 1], alpha = false, disabled = false, onInput, onChange } = {}) {
			let cur = Array.isArray(value) ? [...value] : [1, 1, 1, 1];
			const row = el("div", "rui-ctrl");
			const hd = el("div", "rui-ctrl-hd");
			hd.append(el("span", "rui-ctrl-label", label));
			const wrap = el("div", "rui-color-wrap");
			const line = el("div", "rui-color-row");
			const pick = el("input");
			pick.type = "color";
			pick.value = rgbaToHex(cur);
			pick.disabled = !!disabled;
			const hexInp = el("input", "rui-color-hex");
			hexInp.type = "text";
			hexInp.value = pick.value.toUpperCase();
			hexInp.disabled = !!disabled;
			hexInp.setAttribute("aria-label", `${label} hex`);
			line.append(pick, hexInp);

			let alphaInp = null;
			if (alpha) {
				alphaInp = el("input", "rui-slider rui-color-alpha");
				alphaInp.type = "range";
				alphaInp.min = "0";
				alphaInp.max = "1";
				alphaInp.step = "0.01";
				alphaInp.value = String(cur[3] ?? 1);
				alphaInp.disabled = !!disabled;
				alphaInp.title = "Alpha";
				line.append(alphaInp);
			}

			const read = () => hexToRgba(pick.value, alphaInp ? Number(alphaInp.value) : cur[3] ?? 1) || cur;
			const fireInput = () => {
				cur = read();
				hexInp.value = pick.value.toUpperCase();
				if (onInput) onInput(cur);
			};
			const fireChange = () => {
				cur = read();
				hexInp.value = pick.value.toUpperCase();
				if (onChange) onChange(cur);
			};
			const commitHex = () => {
				const parsed = hexToRgba(hexInp.value, alphaInp ? Number(alphaInp.value) : cur[3] ?? 1);
				if (!parsed) {
					hexInp.value = pick.value.toUpperCase();
					return;
				}
				cur = parsed;
				pick.value = rgbaToHex(cur);
				hexInp.value = pick.value.toUpperCase();
				if (onInput) onInput(cur);
				if (onChange) onChange(cur);
			};

			pick.addEventListener("input", fireInput);
			pick.addEventListener("change", fireChange);
			hexInp.addEventListener("focus", () => hexInp.select());
			hexInp.addEventListener("blur", commitHex);
			hexInp.addEventListener("keydown", (e) => {
				if (e.key === "Enter") {
					commitHex();
					hexInp.blur();
				} else if (e.key === "Escape") {
					hexInp.value = pick.value.toUpperCase();
					hexInp.blur();
				}
			});
			if (alphaInp) {
				alphaInp.addEventListener("input", fireInput);
				alphaInp.addEventListener("change", fireChange);
			}
			wrap.append(line);
			row.append(hd, wrap);
			parentEl.append(row);
			return {
				el: row,
				sync(v) {
					if (!Array.isArray(v)) return;
					cur = [...v];
					if (document.activeElement !== pick && document.activeElement !== hexInp) {
						pick.value = rgbaToHex(cur);
						hexInp.value = pick.value.toUpperCase();
					}
					if (alphaInp && document.activeElement !== alphaInp) {
						alphaInp.value = String(cur[3] ?? 1);
					}
				},
			};
		},

		text(label, { value = "", type = "text", placeholder = "", disabled = false, onChange } = {}) {
			const row = el("div", "rui-ctrl");
			const hd = el("div", "rui-ctrl-hd");
			hd.append(el("span", "rui-ctrl-label", label));
			const inp = el("input", "rui-input");
			inp.type = type;
			inp.value = String(value ?? "");
			if (placeholder) inp.placeholder = placeholder;
			if (type === "password") inp.autocomplete = "off";
			inp.disabled = !!disabled;
			inp.addEventListener("change", () => {
				if (onChange) onChange(inp.value);
			});
			row.append(hd, inp);
			parentEl.append(row);
			return {
				el: row,
				sync(v) {
					if (document.activeElement === inp || v === undefined) return;
					inp.value = String(v);
				},
			};
		},

		passwordRow(label, { buttonLabel = "Save", placeholder = "", onSubmit } = {}) {
			const row = el("div", "rui-ctrl");
			const hd = el("div", "rui-ctrl-hd");
			hd.append(el("span", "rui-ctrl-label", label));
			const line = el("div", "rui-inline");
			const inp = el("input", "rui-input");
			inp.type = "password";
			inp.autocomplete = "off";
			if (placeholder) inp.placeholder = placeholder;
			const btn = el("button", "rui-btn is-compact", buttonLabel);
			btn.type = "button";
			btn.addEventListener("click", async () => {
				if (!onSubmit) return;
				const ok = await onSubmit(inp.value);
				if (ok !== false) inp.value = "";
			});
			line.append(inp, btn);
			row.append(hd, line);
			parentEl.append(row);
			return { el: row, input: inp };
		},

		button(label, { disabled = false, compact = false, onClick } = {}) {
			const btn = el("button", compact ? "rui-btn is-compact" : "rui-btn", label);
			btn.type = "button";
			btn.disabled = !!disabled;
			btn.addEventListener("click", () => {
				if (onClick) onClick();
			});
			parentEl.append(btn);
			return { el: btn };
		},

		separator() {
			const s = el("div", "rui-sep");
			parentEl.append(s);
			return { el: s };
		},
	};
	return api;
}

/**
 * Low-level ImGui-style imperative UI builder.
 * Use directly for custom host chrome (e.g. ESP32 preferences) or via mountRigUi().
 */
export function createUi(hostEl, { layout = "dock", theme } = {}) {
	hostEl.classList.add("rui-root");
	hostEl.classList.toggle("rui-dock", layout === "dock");
	hostEl.classList.toggle("rui-flow", layout === "flow");
	hostEl.classList.toggle("rui-masonry", layout === "masonry");
	if (theme) setTheme(theme, hostEl);

	return {
		clear() {
			hostEl.replaceChildren();
		},

		setTheme(name) {
			setTheme(name, hostEl);
		},

		status(initialText = "") {
			const bar = el("div", "rui-status");
			const dot = el("span", "rui-dot");
			const txt = el("span", "", initialText);
			bar.append(dot, txt);
			hostEl.append(bar);
			return {
				el: bar,
				set(text, level = "ok") {
					txt.textContent = text;
					dot.className = "rui-dot" + (level === "warn" ? " is-warn" : level === "err" ? " is-err" : "");
				},
			};
		},

		panel(title, { collapsed = false, badge = "" } = {}) {
			const card = el("section", "rui-panel");
			if (collapsed) card.classList.add("is-collapsed");
			const hd = el("button", "rui-panel-hd");
			hd.type = "button";
			hd.setAttribute("aria-expanded", String(!collapsed));
			const left = el("span", "rui-panel-hd-left");
			left.append(el("span", "rui-panel-title", title));
			if (badge) left.append(el("span", "rui-badge", badge));
			hd.append(left, el("span", "rui-caret", "▾"));
			hd.addEventListener("click", () => {
				const isCol = card.classList.toggle("is-collapsed");
				hd.setAttribute("aria-expanded", String(!isCol));
			});
			const body = el("div", "rui-panel-body");
			card.append(hd, body);
			hostEl.append(card);
			return { ...makeContainerApi(body), card };
		},
	};
}

/**
 * Mount RigWorks rig.ui.* panels (panel / group / control / action) onto hostEl.
 * Works identically on ESP32 (raw JSON + REST/WS adapter) and RigViewer/RigPlayer (parsed state).
 */
export function mountRigUi(hostEl, source, adapter, opts = {}) {
	if (!hostEl || !source || !adapter) return { dispose() {}, refresh() {} };
	const {
		layout = "dock",
		theme,
		skipCodePanels = false,
		liveCommit = true,
		showAlpha = false,
		preserveExisting = false,
	} = opts;

	const ui = createUi(hostEl, { layout, theme });
	if (!preserveExisting) ui.clear();

	const data = extractRigUi(source);
	const panels = data.panels
		.filter((p) => p.visible !== false)
		.filter((p) => !(skipCodePanels && (p.role === "editor.code" || p.role === "media.code" || p.role === "code")))
		.sort((a, b) => (a.order ?? 0) - (b.order ?? 0));

	const syncers = [];
	const refresh = () => {
		for (const fn of syncers) fn();
	};

	const renderControl = (container, c) => {
		if (c.enabled === false) return;
		const val = adapter.get(c.target, c.propertyKey);
		const label = c.name || c.propertyKey || c.id;
		const ro = !!c.readOnly;
		const writeLive = (v) => {
			if (liveCommit) adapter.set(c.target, c.propertyKey, v);
		};
		const writeFinal = (v) => {
			adapter.set(c.target, c.propertyKey, v);
		};

		let handle = null;
		const isColor =
			c.type === "color" ||
			c.widget === "color" ||
			(c.type === "vec4" && c.propertyKey === "rgba");

		if (isColor) {
			handle = container.color(label, {
				value: Array.isArray(val) ? val : [1, 1, 1, 1],
				alpha: showAlpha || c.type === "vec4",
				disabled: ro,
				onInput: writeLive,
				onChange: writeFinal,
			});
		} else if (c.type === "enum" && c.options?.length) {
			handle = container.choice(label, {
				value: val ?? c.options[0],
				options: c.options,
				disabled: ro,
				onChange: writeFinal,
			});
		} else if (c.type === "bool" || c.widget === "toggle") {
			handle = container.toggle(label, {
				value: !!val,
				disabled: ro,
				onChange: writeFinal,
			});
		} else if ((c.type === "float" || c.type === "int") && (c.widget === "field" || (c.min == null && c.max == null))) {
			handle = container.number(label, {
				value: val ?? 0,
				min: c.min,
				max: c.max,
				step: c.step ?? (c.type === "int" ? 1 : undefined),
				isInt: c.type === "int",
				disabled: ro,
				onChange: writeFinal,
			});
		} else if (c.type === "float" || c.type === "int") {
			handle = container.slider(label, {
				value: val ?? c.min ?? 0,
				min: c.min ?? 0,
				max: c.max ?? 1,
				step: c.step ?? (c.type === "int" ? 1 : undefined),
				isInt: c.type === "int",
				disabled: ro,
				onInput: writeLive,
				onChange: writeFinal,
			});
		} else {
			handle = container.text(label, {
				value: val ?? "",
				disabled: ro,
				onChange: writeFinal,
			});
		}

		if (handle?.sync) {
			syncers.push(() => handle.sync(adapter.get(c.target, c.propertyKey)));
		}
	};

	const renderAction = (container, a) => {
		if (!a.actionId || a.enabled === false) return;
		if (adapter.hasAction && !adapter.hasAction(a.actionId)) return;
		container.button(a.name || a.actionId, {
			onClick: async () => {
				await adapter.action(a.actionId);
				refresh();
			},
		});
	};

	let renderedPanels = 0;
	for (const p of panels) {
		const pGroups = data.groups.filter((g) => g.panel === p.id);
		const pCtrls = data.controls.filter((c) => c.panel === p.id);
		const pActs = data.actions.filter(
			(a) => a.panel === p.id && a.actionId && a.enabled !== false && (!adapter.hasAction || adapter.hasAction(a.actionId)),
		);
		if (!pCtrls.length && !pActs.length) continue;

		const panelApi = ui.panel(p.name || p.id);
		renderedPanels++;

		const renderChildren = (container, parentGroupId) => {
			const items = [
				...pGroups
					.filter((g) => (g.parent || null) === parentGroupId)
					.map((x) => ({ kind: "group", order: x.order ?? 0, x })),
				...pCtrls
					.filter((c) => (c.group || null) === parentGroupId)
					.map((x) => ({ kind: "ctrl", order: x.order ?? 0, x })),
				...pActs
					.filter((a) => (a.group || null) === parentGroupId)
					.map((x) => ({ kind: "act", order: x.order ?? 0, x })),
			].sort((a, b) => a.order - b.order);

			for (const it of items) {
				if (it.kind === "group") {
					const gApi = container.group(it.x.name || it.x.id, {
						orientation: it.x.orientation,
						collapsed: it.x.collapsed,
					});
					renderChildren(gApi, it.x.id);
				} else if (it.kind === "ctrl") {
					renderControl(container, it.x);
				} else {
					renderAction(container, it.x);
				}
			}
		};

		renderChildren(panelApi, null);
	}

	if (!preserveExisting) hostEl.hidden = renderedPanels === 0;
	return {
		refresh,
		setTheme: (name) => setTheme(name, hostEl),
		dispose() {
			if (!preserveExisting) {
				hostEl.replaceChildren();
				hostEl.hidden = true;
			}
		},
	};
}

/**
 * Mount RigKit host preference sections (e.g. ESP32 /api/preferences) using the exact same UI widgets.
 */
export function mountPrefs(hostEl, prefs, { layout = "flow", theme, onPatch, onStaPass, onApPass, onError } = {}) {
	if (!hostEl || !prefs?.sections) return { dispose() {} };
	const ui = createUi(hostEl, { layout, theme });
	ui.clear();

	for (const [id, section] of Object.entries(prefs.sections)) {
		const panel = ui.panel(section.label || id, { badge: id.startsWith("host.") ? "host" : "" });
		const values = section.values || {};
		for (const field of section.fields || []) {
			const cur = values[field.key];
			const label = field.label || field.key;
			const commit = async (val) => {
				try {
					if (onPatch) await onPatch({ sections: { [id]: { [field.key]: val } } });
				} catch (err) {
					if (onError) onError(err);
				}
			};
			if (field.type === "enum") {
				panel.choice(label, { value: cur, options: field.options || [], onChange: commit });
			} else if (field.type === "bool") {
				panel.toggle(label, { value: !!cur, onChange: commit });
			} else if (field.type === "int" || field.type === "float") {
				if (field.min != null && field.max != null && field.max - field.min <= 128) {
					panel.slider(label, {
						value: cur ?? field.min,
						min: field.min,
						max: field.max,
						step: field.type === "int" ? 1 : field.step,
						isInt: field.type === "int",
						onChange: commit,
					});
				} else {
					panel.number(label, {
						value: cur ?? 0,
						min: field.min,
						max: field.max,
						isInt: field.type === "int",
						onChange: commit,
					});
				}
			} else {
				panel.text(label, { value: cur ?? "", onChange: commit });
			}
		}
		if (id === "host.radio" && (onStaPass || onApPass)) {
			panel.separator();
			if (onStaPass) {
				panel.passwordRow("STA password", {
					buttonLabel: "Save",
					placeholder: "8-63 chars (blank = open)",
					onSubmit: async (pass) => {
						try {
							await onStaPass(pass);
							return true;
						} catch (err) {
							if (onError) onError(err);
							return false;
						}
					},
				});
			}
			if (onApPass) {
				panel.passwordRow("AP password", {
					buttonLabel: "Save",
					placeholder: "8-63 chars (blank = open)",
					onSubmit: async (pass) => {
						try {
							await onApPass(pass);
							return true;
						} catch (err) {
							if (onError) onError(err);
							return false;
						}
					},
				});
			}
		}
	}

	return {
		setTheme: (name) => setTheme(name, hostEl),
		dispose() {
			hostEl.replaceChildren();
		},
	};
}
