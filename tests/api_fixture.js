const http = require("node:http");
let count = 0;
let attempt = 0;
let writes = 0;
const server = http.createServer(async (req, res) => {
  const url = new URL(req.url, "http://localhost");
  const json = (value) => {
    res.setHeader("Content-Type", "application/json");
    res.end(JSON.stringify(value));
  };
  if (url.pathname === "/cache") return json({count: ++count});
  if (url.pathname === "/retry") {
    if (++attempt === 1) return res.writeHead(429, {"Retry-After": "1"}).end();
    return json({attempt});
  }
  if (url.pathname === "/slow") return setTimeout(() => json({late: true}), 2500);
  if (url.pathname === "/drop") return req.socket.destroy();
  if (url.pathname === "/malformed") return res.end("{");
  if (url.pathname === "/redirect") return res.writeHead(302, {Location: "/cache"}).end();
  if (url.pathname === "/write-count") return json({count: writes});
  if (url.pathname === "/write-error") {
    ++writes;
    return res.writeHead(503).end();
  }
  if (/^\/4\d\d$/.test(url.pathname)) return res.writeHead(Number(url.pathname.slice(1))).end();
  if (req.method === "HEAD") return res.end();
  let body = "";
  for await (const chunk of req) body += chunk;
  json({method: req.method, json: JSON.parse(body), query: url.searchParams.get("street"),
        fixture: req.headers["x-test"], requestId: req.headers["x-request-id"]});
});
server.listen(Number(process.argv[2]), "127.0.0.1", () => console.log(server.address().port));
