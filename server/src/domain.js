const { z } = require("zod");
const str = z
    .string()
    .max(400)
    .regex(/^[^\x00-\x1f]*$/),
  label = str.trim().min(1).max(80);
const code = z.enum([
  "E11",
  "E211",
  "T11",
  "FR11",
  "RA11",
  "RA211",
  "RA811",
  "BC2",
]);
const list = z.array(z.union([code, z.enum(["LF11", "TF11"])])).max(12);
const fields = {
  type: label,
  address: str.trim().min(1),
  area: str.default("Los Santos"),
  cross: str.optional(),
  priority: z.number().int().min(1).max(3),
  point: z
    .tuple([z.number().min(-3000).max(3000), z.number().min(-3000).max(3000)])
    .nullable().default(null),
  notes: str.default(""),
};
const unit = {
  name: label,
  type: label,
  station: label,
  level: str,
  capacity: z.number().int().min(1).max(30),
  notes: str,
};
const schemas = {
  create: { number:z.string().regex(/^\d{0,6}$/).optional(), ...fields, units: list },
  edit: { id: label, ...fields },
  assign: { id: label, units: list, notes: str },
  remark: { id: label, notes: str.trim().min(1) },
  close: {
    id: label,
    notes: str,
    release: z.record(code.or(z.never()), z.enum(["AVI", "QTR", "OOS"])),
  },
  cancel: { id: label, notes: str },
  mdtAck: { id: label, unit: code },
  status: { id: code, status: label },
  unit: { id: code, ...unit },
  person: {
    id: str.max(40),
    name: label,
    rank: label,
    position: str,
    unit: z.union([code, z.literal("")]),
    notes: str,
  },
  card: { id: label, units: list },
  template: { id: label, text: str.trim().min(1) },
  station: { id: label, point: fields.point },
  grouped: { value: z.boolean() },
};
function check(x, msg) {
  if (!x) throw Error(msg);
}
const has = (a, b) => Object.hasOwn(a, b);
function apply(s, op, input, by, time, rev, allocate) {
  check(has(schemas, op), "Unknown operation");
  let p = z.strictObject(schemas[op]).parse(input),
    id = p.id || "",
    u = s.units[id],
    i = s.calls[id],
    event = op;
  const active = () =>
    check(has(s.calls, id) && !i.end, "Incident unavailable");
  const expand = (a) => [...new Set(a.flatMap((k) => s.groups[k] || k))];
  const crew = (k) => Object.values(s.people).filter((x) => x.unit === k);
  const log = (action, notes = "") =>
    i.timeline.push({ time, by, action, notes });
  function message(kind, ids = i.units, notes = "") {
    let a = [...ids],
      names = [];
    if (s.grouped)
      for (let g of ["TF11", "LF11"])
        if (s.groups[g].every((k) => a.includes(k))) {
          names.push(g === "TF11" ? "Task Force 11" : "Light Force 11");
          a = a.filter((k) => !s.groups[g].includes(k));
        }
    names.push(...a.map((k) => s.units[k].name));
    const data = {
      units: names.join(", "),
      additional_units: names.join(", "),
      address: [i.address, i.area].filter(Boolean).join(", "),
      incident_type_es: s.types[i.type].es,
      update_text: notes,
    };
    if (!names.length && ["initial", "cancel"].includes(kind)) return;
    i.messages.push({
      kind,
      time,
      units: ids,
      text: s.templates[kind].replace(/\{(\w+)\}/g, (m, k) =>
        has(data, k) ? data[k] : m,
      ),
    });
  }
  function change(k, status) {
    let a = s.units[k];
    Object.assign(a, { status, time, by });
    if (a.incident) {
      let r = i.runs.findLast((x) => x.unit === k && !x.clear);
      r[status] ??= time;
      log(k + " / " + status);
      if (["AVI", "QTR", "OOS"].includes(status)) {
        r.clear = time;
        a.incident = "";
        i.units = i.units.filter((x) => x !== k);
      } else if (status !== "DSP") i.state = "Active";
    }
  }
  function assign() {
    let added = expand(p.units).filter((k) => !i.units.includes(k));
    check(added.length, "No new units");
    for (let k of added)
      check(
        !s.units[k].incident && ["QTR", "AVI"].includes(s.units[k].status),
        k + " unavailable",
      );
    const first = !i.dispatch;
    if (first) {
      i.dispatch = time;
      i.state = "Dispatched";
    }
    for (let k of added) {
      s.units[k].incident = id;
      i.units.push(k);
      i.runs.push({ unit: k });
      change(k, "DSP");
    }
    event = first ? "Apparatus Assigned" : "Additional Resources Requested";
    message(first ? s.types[i.type].template : "additional", added);
    log(event, p.notes);
  }
  if (op === "create" || op === "edit") {
    check(has(s.types, p.type), "Invalid type");
    let { units, number, id: ignore, ...details } = p;
    if (op === "create") {
      id = "LS-" + String(rev).padStart(6, "0");
      i = s.calls[id] = {
        ...details,
        display: allocate ? allocate(id,number) : "INC#"+String(rev).padStart(6,"0"),
        id,
        by,
        created: time,
        state: "Pending",
        units: [],
        timeline: [],
        runs: [],
        messages: [],
      };
      log("New Incident", p.notes);
      if (units.length) assign();
      event = "New Incident";
    } else {
      active();
      Object.assign(i, details);
      log("Incident Updated", p.notes);
      if (i.units.length) message("initial");
      if (p.notes) message("update", [], p.notes);
      event = "Incident Updated";
    }
  } else if (op === "assign") {
    active();
    assign();
  } else if (op === "remark") {
    active();
    log("Remarks", p.notes);
    message("update", [], p.notes);
    event = "Incident Updated";
  } else if (op === "close" || op === "cancel") {
    active();
    let cancel = op === "cancel";
    message(op);
    for (let k in p.release ?? {}) check(i.units.includes(k), "Invalid release");
    for (let k of [...i.units]) {
      const unit = s.units[k];
      const to = p.release?.[k];
      if (to) change(k, to);
      else {
        s.units[k].incident = "";
        Object.assign(s.units[k], { time, by });
        log(k + " / assignment released (" + unit.status + ")");
        const run = i.runs.findLast((x) => x.unit === k && !x.clear);
        if (run) {
          run.clear = time;
          if (!["AVI", "QTR"].includes(unit.status)) run.held = time;
        }
      }
    }
    i.units = [];
    i.end = time;
    i.state = cancel ? "Cancelled" : "Closed";
    event = "Incident " + i.state;
    log(event, p.notes);
  } else if (op === "mdtAck") {
    active();
    check(s.units[p.unit]?.incident === id, "Assignment no longer active");
    const run = i.runs.findLast(row => row.unit === p.unit && !row.clear);
    check(run && !run.acknowledged, "Dispatch already acknowledged");
    run.acknowledged = time;
    event = "Dispatch acknowledged";
    log(event, p.unit);
  } else if (op === "status") {
    // Dispatcher status controls are an administrative override. Operational
    // updates may arrive out of order, so accept any known status here.
    check(has(s.statuses, p.status), "Invalid status");
    i = s.calls[u.incident];
    change(id, p.status);
    event = "Apparatus Updated";
  } else if (op === "unit") {
    check(p.capacity >= crew(id).length, "Crew exceeds capacity");
    Object.assign(u, p, { by, time });
  } else if (op === "person") {
    check(!id || has(s.people, id), "Unknown member");
    check(
      s.ranks.includes(p.rank) && s.positions.includes(p.position),
      "Invalid rank or position",
    );
    check(
      !Object.values(s.people).some(
        (x) => x.name.toLowerCase() === p.name.toLowerCase() && x.id !== id,
      ),
      "Duplicate name",
    );
    check(
      !p.unit ||
        crew(p.unit).filter((x) => x.id !== id).length <
          s.units[p.unit].capacity,
      "Unit full",
    );
    id = id || require("node:crypto").randomUUID();
    for (let k of [s.people[id]?.unit, p.unit])
      if (k) Object.assign(s.units[k], { by, time });
    s.people[id] = { ...p, id };
  } else if (op === "card") {
    check(has(s.cards, id), "Invalid type");
    s.cards[id] = [...new Set(p.units)];
  } else if (op === "template") {
    check(has(s.templates, id), "Invalid template");
    s.templates[id] = p.text;
  } else if (op === "station") {
    check(Object.values(s.units).some(u=>String(u.station)===id), "Invalid station");
    s.locations.stations = {...s.locations.stations,[id]:p.point};
    if(id==="11") s.locations.station=p.point;
    event="Station location updated";
  } else if (op === "grouped") s.grouped = p.value;
  return { event, id, call: i?.id || "" };
}
module.exports = { apply, check };
