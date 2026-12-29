import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import {
  chmodSync,
  existsSync,
  mkdirSync,
  mkdtempSync,
  readFileSync,
  realpathSync,
  rmSync,
  statSync,
  writeFileSync,
} from "node:fs";
import { createRequire } from "node:module";
import { tmpdir } from "node:os";
import { delimiter, dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { after, test } from "node:test";
import {
  PLATFORM_PACKAGES,
  binaryFileName,
  platformBinaryPackage,
  resolveBinaryPath,
  resolvePlatformPackageBinary,
} from "../bin/bloody-web.mjs";

const tempDirs = [];

function makeTempDir(prefix) {
  const dir = realpathSync(mkdtempSync(join(tmpdir(), prefix)));
  tempDirs.push(dir);
  return dir;
}

after(() => {
  for (const dir of tempDirs) {
    rmSync(dir, { recursive: true, force: true });
  }
});

function writeExecutable(filePath, content) {
  mkdirSync(dirname(filePath), { recursive: true });
  writeFileSync(filePath, content, "utf8");
  if (process.platform !== "win32") {
    chmodSync(filePath, 0o755);
  }
  return filePath;
}

function makePackageFixture(packageName, platform) {
  const root = makeTempDir("bw-cli-pkg-");
  const packageDir = join(root, "node_modules", ...packageName.split("/"));
  mkdirSync(packageDir, { recursive: true });
  writeFileSync(
    join(packageDir, "package.json"),
    JSON.stringify({ name: packageName, version: "0.1.0", main: binaryFileName(platform) }),
    "utf8",
  );
  const binaryPath = writeExecutable(
    join(packageDir, binaryFileName(platform)),
    "#!/bin/sh\nexit 0\n",
  );
  return {
    root,
    binaryPath,
    requireFn: createRequire(join(root, "package.json")),
  };
}

function makeRepoWithDevBinary() {
  const repoRoot = makeTempDir("bw-cli-repo-");
  const devBinary = writeExecutable(
    join(repoRoot, "build", "bloody-web"),
    "#!/bin/sh\nexit 0\n",
  );
  return { repoRoot, devBinary };
}

function makeEmptyRequire() {
  const root = makeTempDir("bw-cli-empty-");
  return createRequire(join(root, "package.json"));
}

test("platform binary package mapping covers the five supported targets", () => {
  assert.deepEqual(PLATFORM_PACKAGES, {
    "darwin-arm64": "@bloody-web/cli-darwin-arm64",
    "darwin-x64": "@bloody-web/cli-darwin-x64",
    "linux-x64": "@bloody-web/cli-linux-x64-gnu",
    "linux-arm64": "@bloody-web/cli-linux-arm64-gnu",
    "win32-x64": "@bloody-web/cli-win32-x64-msvc",
  });
  assert.equal(platformBinaryPackage("darwin", "arm64"), "@bloody-web/cli-darwin-arm64");
  assert.equal(platformBinaryPackage("darwin", "x64"), "@bloody-web/cli-darwin-x64");
  assert.equal(platformBinaryPackage("linux", "x64"), "@bloody-web/cli-linux-x64-gnu");
  assert.equal(platformBinaryPackage("linux", "arm64"), "@bloody-web/cli-linux-arm64-gnu");
  assert.equal(platformBinaryPackage("win32", "x64"), "@bloody-web/cli-win32-x64-msvc");
  assert.equal(platformBinaryPackage("freebsd", "x64"), null);
  assert.equal(platformBinaryPackage("linux", "ia32"), null);
  assert.equal(binaryFileName("win32"), "bloody-web.exe");
  assert.equal(binaryFileName("darwin"), "bloody-web");
  assert.equal(Object.keys(PLATFORM_PACKAGES).length, 5);
});

test("optional platform package resolution finds the packaged binary", () => {
  const platform = process.platform === "win32" ? "win32" : "darwin";
  const fixture = makePackageFixture("@bloody-web/cli-darwin-arm64", platform);
  assert.equal(
    resolvePlatformPackageBinary("@bloody-web/cli-darwin-arm64", platform, fixture.requireFn),
    fixture.binaryPath,
  );
  assert.equal(
    resolvePlatformPackageBinary("@bloody-web/cli-darwin-x64", platform, fixture.requireFn),
    null,
  );
  assert.equal(resolvePlatformPackageBinary("", platform, fixture.requireFn), null);
  assert.equal(
    resolvePlatformPackageBinary("@bloody-web/cli-darwin-arm64", platform, makeEmptyRequire()),
    null,
  );
});

test("resolution order prefers BLOODY_WEB_CLI_BIN over package and local build", () => {
  const platform = process.platform === "win32" ? "win32" : "darwin";
  const fixture = makePackageFixture("@bloody-web/cli-darwin-arm64", platform);
  const { repoRoot } = makeRepoWithDevBinary();
  const overridePath = writeExecutable(
    join(fixture.root, "override-binary"),
    "#!/bin/sh\nexit 0\n",
  );
  const resolved = resolveBinaryPath({
    env: { BLOODY_WEB_CLI_BIN: overridePath },
    platform,
    arch: "arm64",
    require: fixture.requireFn,
    repoRoot,
    build: () => {
      throw new Error("build fallback must not run when override is set");
    },
  });
  assert.equal(resolved, overridePath);
  assert.throws(
    () =>
      resolveBinaryPath({
        env: { BLOODY_WEB_CLI_BIN: join(fixture.root, "missing-binary") },
        platform,
        arch: "arm64",
        require: fixture.requireFn,
        repoRoot,
      }),
    /BLOODY_WEB_CLI_BIN/,
  );
});

test("resolution order prefers optional platform package over local build", () => {
  const platform = process.platform === "win32" ? "win32" : "darwin";
  const fixture = makePackageFixture("@bloody-web/cli-darwin-arm64", platform);
  const { repoRoot } = makeRepoWithDevBinary();
  const resolved = resolveBinaryPath({
    env: {},
    platform,
    arch: "arm64",
    require: fixture.requireFn,
    repoRoot,
    build: () => null,
  });
  assert.equal(resolved, fixture.binaryPath);
});

test("resolution falls back to repo build/bloody-web when package is absent", () => {
  const platform = process.platform === "win32" ? "win32" : "darwin";
  const { repoRoot, devBinary } = makeRepoWithDevBinary();
  const resolved = resolveBinaryPath({
    env: {},
    platform,
    arch: "arm64",
    require: makeEmptyRequire(),
    repoRoot,
    build: () => null,
  });
  assert.equal(resolved, devBinary);
});

test(
  "resolution builds cli.main with blood when manifest and toolchain exist",
  { skip: process.platform === "win32" },
  () => {
    const repoRoot = makeTempDir("bw-cli-build-repo-");
    mkdirSync(join(repoRoot, "cli"), { recursive: true });
    writeFileSync(join(repoRoot, "cli", "package.blood"), "Package { name: \"cli\" }\n", "utf8");
    const fakeBinDir = makeTempDir("bw-cli-fake-blood-");
    writeExecutable(
      join(fakeBinDir, "blood"),
      [
        "#!/bin/sh",
        'out=""',
        'previous=""',
        'for arg in "$@"; do',
        '  if [ "$previous" = "-o" ]; then',
        '    out="$arg"',
        "  fi",
        '  previous="$arg"',
        "done",
        'if [ -z "$out" ]; then',
        "  exit 2",
        "fi",
        'mkdir -p "$(dirname "$out")"',
        'printf \'#!/bin/sh\\nexit 0\\n\' > "$out"',
        'chmod 755 "$out"',
        "exit 0",
        "",
      ].join("\n"),
    );
    const env = {
      ...process.env,
      PATH: `${fakeBinDir}${delimiter}${process.env.PATH ?? ""}`,
    };
    const resolved = resolveBinaryPath({
      env,
      platform: process.platform,
      arch: process.arch,
      require: makeEmptyRequire(),
      repoRoot,
    });
    assert.equal(resolved, join(repoRoot, "build", "bloody-web"));
    assert.ok(existsSync(resolved));
  },
);

test("resolution reports a clear error when no binary can be found", () => {
  const repoRoot = makeTempDir("bw-cli-no-binary-");
  assert.throws(
    () =>
      resolveBinaryPath({
        env: { PATH: "" },
        platform: "freebsd",
        arch: "x64",
        require: makeEmptyRequire(),
        repoRoot,
      }),
    /unable to locate the bloody-web binary/,
  );
});

test(
  "bin wrapper forwards args, stdio, and exit code to resolved binary",
  { skip: process.platform === "win32" },
  () => {
    const fixtureRoot = makeTempDir("bw-cli-wrapper-");
    const fakeBinary = writeExecutable(
      join(fixtureRoot, "fake-bloody-web"),
      [
        "#!/usr/bin/env node",
        'process.stdout.write("args:" + process.argv.slice(2).join(",") + "\\n");',
        "process.exit(7);",
        "",
      ].join("\n"),
    );
    const wrapperPath = fileURLToPath(new URL("../bin/bloody-web.mjs", import.meta.url));
    const result = spawnSync(process.execPath, [wrapperPath, "alpha", "--beta", "gamma"], {
      env: { ...process.env, BLOODY_WEB_CLI_BIN: fakeBinary },
      encoding: "utf8",
    });
    assert.equal(result.status, 7);
    assert.equal(result.stdout, "args:alpha,--beta,gamma\n");
  },
);

test("cli entry point has an executable shebang", () => {
  const binPath = fileURLToPath(new URL("../bin/bloody-web.mjs", import.meta.url));
  const content = readFileSync(binPath, "utf8");
  assert.ok(content.startsWith("#!/usr/bin/env node\n"));
  if (process.platform !== "win32") {
    assert.ok((statSync(binPath).mode & 0o111) !== 0);
  }
});

test("bundled schema covers required bloody-web.json sections and resolves refs", () => {
  const schemaPath = fileURLToPath(new URL("../schema/bloody-web.schema.json", import.meta.url));
  const schema = JSON.parse(readFileSync(schemaPath, "utf8"));
  assert.match(schema.$schema, /2020-12/);
  for (const key of ["productName", "version", "identifier", "build", "app", "bundle", "plugins"]) {
    assert.ok(key in schema.properties, `missing root property ${key}`);
  }
  for (const key of ["windows", "security", "trayIcon", "macOSPrivateApi"]) {
    assert.ok(key in schema.definitions.AppConfig.properties, `missing app property ${key}`);
  }
  for (const key of ["targets", "icon", "resources", "externalBin", "macOS", "linux", "windows"]) {
    assert.ok(key in schema.definitions.BundleConfig.properties, `missing bundle property ${key}`);
  }
  const raw = readFileSync(schemaPath, "utf8");
  const refs = raw.match(/"#\/[^"]+"/g) ?? [];
  assert.ok(refs.length > 0);
  for (const quoted of refs) {
    const pointer = quoted.slice(1, -1).replace(/^#\//, "");
    let current = schema;
    for (const segment of pointer.split("/")) {
      assert.ok(
        current !== null && typeof current === "object" && segment in current,
        `unresolved ref #/${pointer}`,
      );
      current = current[segment];
    }
  }
  const repoSchemaPath = fileURLToPath(
    new URL("../../../schema/bloody-web.schema.json", import.meta.url),
  );
  if (existsSync(repoSchemaPath)) {
    assert.equal(readFileSync(repoSchemaPath, "utf8"), raw);
  }
});
