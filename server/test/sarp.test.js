const {test} = require("node:test");
const assert = require("node:assert/strict");
const {createSarp} = require("../src/sarp");
const config = {SARP_API_TOKEN: "fixture", LSFD_FACTION_ID: "123"};
const json = (data) => Response.json(data);

test("fixed SARP origin, shared cache and metadata-only diagnostics", async () => {
  let time = 1000;
  const requests = [];
  const service = createSarp(config, {
    now: () => time, sleep: async ms => { time += ms; },
    fetcher: async (url, options) => {
      assert.ok(url.startsWith("https://api.gta-rol.com/api/"));
      assert.equal(options.headers.Authorization, "Bearer fixture");
      assert.equal(options.redirect, "manual");
      assert.equal(options.method, "GET");
      requests.push({url, time});
      if (url.endsWith("/online"))
        return json([{character_id: 9, account_name: "private profile"}]);
      if (url.includes("/faction/motd/")) return json({motd: "private message"});
      if (url.includes("/faction/123") || url.endsWith("/factions/123"))
        return json({bank: "private bank"});
      return json([]);
    },
  });
  const first = service.refresh();
  assert.equal(first, service.refresh());
  const result = await first;
  assert.equal(result.requests, 8);
  assert.equal(result.errors, 0);
  assert.ok(result.checks.every(check => check.http === 200 && !check.stale));
  assert.ok(requests.every((request, i) => !i || request.time - requests[i-1].time >= 1100));
  assert.doesNotMatch(JSON.stringify(result), /private profile|private bank|private message|fixture/);
  assert.deepEqual(await service.refresh(), result);
  time += 300001;
  assert.ok(service.status().checks.every(check => check.stale));
});

test("401 and public-route 403 stop the sweep, and 429 honors Retry-After", async () => {
  for (const status of [401, 403, 429]) {
    let time = 1000;
    const service = createSarp(config, {
      now: () => time,
      fetcher: async () => new Response("<html>fixture</html>", {
        status, headers: {"Retry-After": "600"}
      }),
    });
    const result = await service.refresh();
    assert.equal(result.requests, 1);
    assert.equal(result.errors, 1);
    assert.equal(result.checks[0].http, status);
    assert.equal((await service.refresh()).requests, 1);
    assert.equal(result.nextAllowedAt, time + (status === 429 ? 600000 : 300000));
  }
});

test("rejects foreign URLs and malformed bodies", async () => {
  const disabled = createSarp({...config, SARP_API_BASE_URL: "https://example.com/api"},
    {fetcher: async () => assert.fail("foreign origin")});
  assert.equal((await disabled.refresh()).configuration, "invalid-configuration");
  const service = createSarp({SARP_API_TOKEN: "fixture"}, {
    sleep: async () => {},
    fetcher: async (url) => url.endsWith("/online") ?
      json([{account_id: 1}]) : new Response("{", {headers: {"Content-Type": "application/json"}}),
  });
  const result = await service.refresh();
  assert.equal(result.errors, 2);
  assert.deepEqual(result.checks.map(check => check.error), ["invalid-json", "unexpected-shape"]);
  assert.ok(result.checks.every(check => check.stale));
});
