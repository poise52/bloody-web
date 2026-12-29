// Node test suite covering create-bloody-web argument helpers and scaffolded outputs.
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import {
  existsSync,
  mkdirSync,
  mkdtempSync,
  readdirSync,
  readFileSync,
  rmSync,
  writeFileSync,
} from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { after, test } from "node:test";
import {
  PACKAGE_MANAGERS,
  TEMPLATES,
  bloodNamespaceFrom,
  defaultIdentifier,
  normalizeProjectName,
  parseArgs,
  productNameFrom,
  validateIdentifier,
} from "../bin/create-bloody-web.mjs";

const BIN_PATH = fileURLToPath(new URL("../bin/create-bloody-web.mjs", import.meta.url));
const PACKAGE_JSON_PATH = fileURLToPath(new URL("../package.json", import.meta.url));
const REPO_SCHEMA_PATH = fileURLToPath(
  new URL("../../../schema/bloody-web.schema.json", import.meta.url),
);
const REPO_TEMPLATES_PATH = fileURLToPath(
  new URL("../../../templates/", import.meta.url),
);

const tempDirs = [];

function makeTempDir(prefix) {
  const dir = mkdtempSync(join(tmpdir(), prefix));
  tempDirs.push(dir);
  return dir;
}

after(() => {
  for (const dir of tempDirs) {
    rmSync(dir, { recursive: true, force: true });
  }
});

function runCli(args, cwd) {
  return spawnSync(process.execPath, [BIN_PATH, ...args], {
    cwd,
    encoding: "utf8",
    env: { ...process.env, CI: "1" },
  });
}

function listFilesRecursive(directory, prefix = "") {
  const output = [];
  for (const entry of readdirSync(directory, { withFileTypes: true })) {
    const relativePath = prefix.length > 0 ? `${prefix}/${entry.name}` : entry.name;
    const fullPath = join(directory, entry.name);
    if (entry.isDirectory()) {
      output.push(...listFilesRecursive(fullPath, relativePath));
    } else {
      output.push(relativePath);
    }
  }
  return output.sort();
}

function readJson(filePath) {
  return JSON.parse(readFileSync(filePath, "utf8"));
}

function assertCommentPolicy(content, label) {
  const lines = content.split("\n");
  assert.ok(lines[0].startsWith("//"), `${label} must start with a // header comment`);
  let headerLines = 0;
  while (headerLines < lines.length && lines[headerLines].startsWith("//")) {
    headerLines += 1;
  }
  assert.ok(headerLines >= 1 && headerLines <= 3, `${label} header must be 1-3 lines`);
  const remainder = lines.slice(headerLines).join("\n");
  assert.ok(!remainder.includes("//"), `${label} must not contain inline // comments`);
  assert.ok(!remainder.includes("/*") && !remainder.includes("*/"), `${label} must not contain block comments`);
}

function assertConfigMatchesSchema(config) {
  if (!existsSync(REPO_SCHEMA_PATH)) {
    return;
  }
  const schema = readJson(REPO_SCHEMA_PATH);
  for (const key of Object.keys(config)) {
    assert.ok(key in schema.properties, `unexpected root key ${key} in bloody-web.json`);
  }
  for (const key of Object.keys(config.build)) {
    assert.ok(
      key in schema.definitions.BuildConfig.properties,
      `unexpected build key ${key} in bloody-web.json`,
    );
  }
  for (const key of Object.keys(config.app)) {
    assert.ok(
      key in schema.definitions.AppConfig.properties,
      `unexpected app key ${key} in bloody-web.json`,
    );
  }
  for (const windowConfig of config.app.windows) {
    for (const key of Object.keys(windowConfig)) {
      assert.ok(
        key in schema.definitions.WindowConfig.properties,
        `unexpected window key ${key} in bloody-web.json`,
      );
    }
  }
  for (const key of Object.keys(config.app.security)) {
    assert.ok(
      key in schema.definitions.SecurityConfig.properties,
      `unexpected security key ${key} in bloody-web.json`,
    );
  }
  for (const key of Object.keys(config.bundle)) {
    assert.ok(
      key in schema.definitions.BundleConfig.properties,
      `unexpected bundle key ${key} in bloody-web.json`,
    );
  }
}

test("argument helpers and name derivation follow project rules", () => {
  assert.deepEqual([...TEMPLATES], ["vanilla", "react", "vue", "svelte", "solid"]);
  assert.deepEqual([...PACKAGE_MANAGERS], ["npm", "bun", "pnpm", "yarn"]);
  const parsed = parseArgs([
    "--",
    "my-app",
    "--template=react",
    "--pm",
    "bun",
    "--identifier",
    "com.example.app",
    "--name",
    "my-app",
    "--yes",
  ]);
  assert.equal(parsed.target, "my-app");
  assert.equal(parsed.template, "react");
  assert.equal(parsed.pm, "bun");
  assert.equal(parsed.identifier, "com.example.app");
  assert.equal(parsed.name, "my-app");
  assert.equal(parsed.yes, true);
  assert.throws(() => parseArgs(["--template"]), /requires a value/);
  assert.throws(() => parseArgs(["--unknown"]), /unknown option/);
  assert.equal(normalizeProjectName("My-App"), "my-app");
  assert.throws(() => normalizeProjectName("Bad Name!"), /project name/);
  assert.equal(validateIdentifier("dev.acme.my-app"), "dev.acme.my-app");
  assert.throws(() => validateIdentifier("nodot"), /identifier/);
  assert.equal(productNameFrom("my-app"), "My App");
  assert.equal(bloodNamespaceFrom("my-app"), "my_app");
  assert.equal(bloodNamespaceFrom("1demo"), "app_1demo");
  assert.equal(defaultIdentifier("my-app"), "com.example.myapp");
});

test("scaffolds every template with valid manifest, Blood backend, and frontend files", () => {
  const frameworkFiles = {
    vanilla: ["src/main.ts"],
    react: ["src/main.tsx", "src/App.tsx"],
    vue: ["src/main.ts", "src/App.vue"],
    svelte: ["src/main.ts", "src/App.svelte", "svelte.config.js"],
    solid: ["src/main.tsx", "src/App.tsx"],
  };
  const entryPoints = {
    vanilla: "/src/main.ts",
    react: "/src/main.tsx",
    vue: "/src/main.ts",
    svelte: "/src/main.ts",
    solid: "/src/main.tsx",
  };
  const frameworkDependencies = {
    vanilla: null,
    react: "react",
    vue: "vue",
    svelte: "svelte",
    solid: "solid-js",
  };

  for (const template of TEMPLATES) {
    const parent = makeTempDir("bw-create-");
    const target = join(parent, "my-app");
    const result = runCli(
      [
        target,
        "--name",
        "my-app",
        "--template",
        template,
        "--pm",
        "npm",
        "--identifier",
        "com.example.app",
        "--yes",
      ],
      parent,
    );
    assert.equal(result.status, 0, `${template} scaffold failed: ${result.stderr}`);

    const expectedFiles = [
      ".gitignore",
      "README.md",
      "bloody-web.json",
      "index.html",
      "package.json",
      "src-blood/main.blood",
      "src-blood/package.blood",
      "src/bloody.ts",
      "src/style.css",
      "tsconfig.json",
      "vite.config.ts",
      ...frameworkFiles[template],
    ].sort();
    assert.deepEqual(listFilesRecursive(target), expectedFiles);

    const manifest = readJson(join(target, "package.json"));
    assert.equal(manifest.name, "my-app");
    assert.equal(manifest.private, true);
    assert.equal(manifest.version, "0.1.0");
    assert.equal(manifest.type, "module");
    assert.equal(manifest.engines.node, ">=22.18.0");
    assert.equal(manifest.scripts.bloody, "bloody-web");
    assert.equal(manifest.scripts.dev, "vite");
    assert.equal(typeof manifest.dependencies["@bloody-web/api"], "string");
    assert.equal(typeof manifest.devDependencies["@bloody-web/cli"], "string");
    const frameworkDependency = frameworkDependencies[template];
    if (frameworkDependency !== null) {
      assert.equal(
        typeof manifest.dependencies[frameworkDependency],
        "string",
        `${template} must depend on ${frameworkDependency}`,
      );
    }
    if (template === "solid") {
      assert.equal(manifest.dependencies["solid-js"], "^1.9.21");
    }
    const templateManifestPath = join(REPO_TEMPLATES_PATH, template, "package.json");
    if (existsSync(templateManifestPath)) {
      const templateManifest = readJson(templateManifestPath);
      assert.deepEqual(
        manifest.dependencies,
        templateManifest.dependencies,
        `${template} dependencies must match templates/${template}/package.json`,
      );
      assert.deepEqual(
        manifest.devDependencies,
        templateManifest.devDependencies,
        `${template} devDependencies must match templates/${template}/package.json`,
      );
    }

    const tsconfig = readJson(join(target, "tsconfig.json"));
    if (typeof tsconfig.extends === "string" && !tsconfig.extends.startsWith(".")) {
      const pkgName = tsconfig.extends.startsWith("@")
        ? tsconfig.extends.split("/").slice(0, 2).join("/")
        : tsconfig.extends.split("/")[0];
      assert.ok(
        pkgName in manifest.devDependencies || pkgName in manifest.dependencies,
        `${template} tsconfig.json extends missing package ${pkgName}`,
      );
    }
    const templateTsconfigPath = join(REPO_TEMPLATES_PATH, template, "tsconfig.json");
    if (existsSync(templateTsconfigPath)) {
      assert.deepEqual(
        tsconfig,
        readJson(templateTsconfigPath),
        `${template} tsconfig.json must match templates/${template}/tsconfig.json`,
      );
    }

    const config = readJson(join(target, "bloody-web.json"));
    assert.match(config.$schema, /bloody-web\.schema\.json$/);
    assert.equal(config.productName, "My App");
    assert.equal(config.version, "0.1.0");
    assert.equal(config.identifier, "com.example.app");
    assert.equal(config.build.beforeDevCommand, "npm run dev");
    assert.equal(config.build.beforeBuildCommand, "npm run build");
    assert.equal(config.build.devUrl, "http://localhost:5173");
    assert.equal(config.build.frontendDist, "dist");
    assert.equal(config.build.entry, "my_app.main");
    assert.equal(config.app.windows.length, 1);
    assert.equal(config.app.windows[0].label, "main");
    assert.equal(config.app.windows[0].title, "My App");
    assert.match(config.app.security.csp, /default-src 'self'/);
    assert.ok(config.app.security.allowedOrigins.includes("bloody://localhost"));
    assert.equal(config.app.macOSPrivateApi, false);
    assert.equal(config.bundle.active, true);
    assert.equal(config.bundle.targets, "all");
    assert.deepEqual(config.plugins, {});
    assertConfigMatchesSchema(config);

    const packageBlood = readFileSync(join(target, "src-blood/package.blood"), "utf8");
    assertCommentPolicy(packageBlood, `${template} package.blood`);
    assert.ok(packageBlood.includes("Package {"));
    assert.ok(packageBlood.includes('name: "my_app"'));
    assert.ok(packageBlood.includes('version: "0.1.0"'));
    assert.ok(packageBlood.includes("caps: []"));
    assert.ok(packageBlood.includes("test_caps: []"));

    const mainBlood = readFileSync(join(target, "src-blood/main.blood"), "utf8");
    assertCommentPolicy(mainBlood, `${template} main.blood`);
    assert.ok(mainBlood.includes("namespace my_app"));
    assert.ok(mainBlood.includes('register_public("ping"'));
    assert.ok(mainBlood.includes("pub fn main()"));

    const html = readFileSync(join(target, "index.html"), "utf8");
    assert.ok(html.includes("My App"));
    assert.ok(html.includes(`src="${entryPoints[template]}"`));
    assert.ok(html.includes('type="module"'));
    assert.ok(!/\son[a-z]+\s*=/i.test(html));
    assert.ok(!/\sstyle\s*=/i.test(html));

    const styleCss = readFileSync(join(target, "src/style.css"), "utf8");
    assert.ok(styleCss.includes(".skip-link"));
    assert.ok(styleCss.includes("prefers-color-scheme"));

    for (const relativePath of listFilesRecursive(target)) {
      const content = readFileSync(join(target, relativePath), "utf8");
      assert.doesNotMatch(
        content,
        /\{\{[A-Z_]+\}\}/,
        `${template} ${relativePath} contains an unreplaced placeholder`,
      );
    }
  }
});

test("package manager flag drives bloody-web.json commands", () => {
  const expected = {
    npm: { dev: "npm run dev", build: "npm run build" },
    bun: { dev: "bun run dev", build: "bun run build" },
    pnpm: { dev: "pnpm dev", build: "pnpm build" },
    yarn: { dev: "yarn dev", build: "yarn build" },
  };
  for (const pm of PACKAGE_MANAGERS) {
    const parent = makeTempDir("bw-create-pm-");
    const target = join(parent, "pm-app");
    const result = runCli(
      [target, "--template", "vanilla", "--pm", pm, "--name", "pm-app", "--yes"],
      parent,
    );
    assert.equal(result.status, 0, `${pm} scaffold failed: ${result.stderr}`);
    const config = readJson(join(target, "bloody-web.json"));
    assert.equal(config.build.beforeDevCommand, expected[pm].dev);
    assert.equal(config.build.beforeBuildCommand, expected[pm].build);
  }
});

test("--yes uses defaults and --name derives the target directory", () => {
  const parent = makeTempDir("bw-create-defaults-");
  const defaultResult = runCli(["--yes"], parent);
  assert.equal(defaultResult.status, 0, defaultResult.stderr);
  const defaultTarget = join(parent, "bloody-app");
  assert.ok(existsSync(defaultTarget));
  const defaultManifest = readJson(join(defaultTarget, "package.json"));
  assert.equal(defaultManifest.name, "bloody-app");
  const defaultConfig = readJson(join(defaultTarget, "bloody-web.json"));
  assert.equal(defaultConfig.productName, "Bloody App");
  assert.equal(defaultConfig.identifier, "com.example.bloodyapp");
  assert.equal(defaultConfig.build.beforeDevCommand, "npm run dev");

  const nameResult = runCli(["--name", "my-tool", "--yes"], parent);
  assert.equal(nameResult.status, 0, nameResult.stderr);
  const namedTarget = join(parent, "my-tool");
  assert.ok(existsSync(namedTarget));
  const namedManifest = readJson(join(namedTarget, "package.json"));
  assert.equal(namedManifest.name, "my-tool");
  assert.equal(readJson(join(namedTarget, "bloody-web.json")).productName, "My Tool");
});

test("existing empty target directory is accepted and non-empty directory is refused", () => {
  const parent = makeTempDir("bw-create-existing-");
  const emptyTarget = join(parent, "empty-app");
  mkdirSync(emptyTarget, { recursive: true });
  const emptyResult = runCli(
    [emptyTarget, "--template", "vue", "--name", "empty-app", "--yes"],
    parent,
  );
  assert.equal(emptyResult.status, 0, emptyResult.stderr);
  assert.ok(existsSync(join(emptyTarget, "bloody-web.json")));

  const nonEmptyTarget = join(parent, "filled-app");
  mkdirSync(nonEmptyTarget, { recursive: true });
  writeFileSync(join(nonEmptyTarget, "keep.txt"), "do not overwrite\n", "utf8");
  const refused = runCli(
    [nonEmptyTarget, "--template", "vue", "--name", "filled-app", "--yes"],
    parent,
  );
  assert.notEqual(refused.status, 0);
  assert.match(refused.stderr, /not empty/);
  assert.equal(readFileSync(join(nonEmptyTarget, "keep.txt"), "utf8"), "do not overwrite\n");
  assert.equal(existsSync(join(nonEmptyTarget, "package.json")), false);
});

test("invalid template, package manager, identifier, and name fail cleanly", () => {
  const parent = makeTempDir("bw-create-invalid-");
  const badTemplate = runCli(
    [join(parent, "a"), "--template", "angular", "--yes"],
    parent,
  );
  assert.notEqual(badTemplate.status, 0);
  assert.match(badTemplate.stderr, /unknown template: angular/);

  const badPm = runCli([join(parent, "b"), "--pm", "deno", "--yes"], parent);
  assert.notEqual(badPm.status, 0);
  assert.match(badPm.stderr, /unknown package manager: deno/);

  const badIdentifier = runCli(
    [join(parent, "c"), "--identifier", "invalid", "--yes"],
    parent,
  );
  assert.notEqual(badIdentifier.status, 0);
  assert.match(badIdentifier.stderr, /identifier/);

  const badName = runCli([join(parent, "d"), "--name", "Bad Name!", "--yes"], parent);
  assert.notEqual(badName.status, 0);
  assert.match(badName.stderr, /project name/);
});

test("help and version flags print usage and package version", () => {
  const parent = makeTempDir("bw-create-help-");
  const help = runCli(["--help"], parent);
  assert.equal(help.status, 0);
  assert.match(help.stdout, /create-bloody-web/);
  assert.match(help.stdout, /--template/);
  assert.match(help.stdout, /--identifier/);

  const version = runCli(["--version"], parent);
  assert.equal(version.status, 0);
  const manifest = readJson(PACKAGE_JSON_PATH);
  assert.equal(version.stdout.trim(), manifest.version);
});

test("generator entry point starts with a node shebang", () => {
  const content = readFileSync(BIN_PATH, "utf8");
  assert.ok(content.startsWith("#!/usr/bin/env node\n"));
});
