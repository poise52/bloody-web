#!/usr/bin/env node
import {
  existsSync,
  mkdirSync,
  readdirSync,
  readFileSync,
  statSync,
  writeFileSync,
} from "node:fs";
import { basename, dirname, join, relative, resolve } from "node:path";
import { createInterface } from "node:readline/promises";
import { fileURLToPath } from "node:url";

const TEMPLATE_ROOT = fileURLToPath(new URL("./templates/", import.meta.url));
const PACKAGE_ROOT = fileURLToPath(new URL("../", import.meta.url));
const SCHEMA_URL =
  "https://raw.githubusercontent.com/poise52/bloody-web/main/schema/bloody-web.schema.json";

export const TEMPLATES = Object.freeze(["vanilla", "react", "vue", "svelte", "solid"]);
export const PACKAGE_MANAGERS = Object.freeze(["npm", "bun", "pnpm", "yarn"]);

const TEMPLATE_META = Object.freeze({
  vanilla: {
    label: "Vanilla TypeScript",
    entry: "/src/main.ts",
    dependencies: {},
    devDependencies: {
      typescript: "^7.1.2",
      vite: "^8.4.6",
    },
    typecheck: "tsc --noEmit",
    build: "tsc --noEmit && vite build",
  },
  react: {
    label: "React",
    entry: "/src/main.tsx",
    dependencies: {
      react: "^19.3.1",
      "react-dom": "^19.3.1",
    },
    devDependencies: {
      "@types/react": "^19.3.4",
      "@types/react-dom": "^19.3.0",
      "@vitejs/plugin-react": "^6.4.0",
      typescript: "^7.1.2",
      vite: "^8.4.6",
    },
    typecheck: "tsc --noEmit",
    build: "tsc --noEmit && vite build",
  },
  vue: {
    label: "Vue 3",
    entry: "/src/main.ts",
    dependencies: {
      vue: "^3.5.48",
    },
    devDependencies: {
      "@vitejs/plugin-vue": "^6.1.2",
      typescript: "^5.9.3",
      vite: "^8.4.6",
      "vue-tsc": "^3.4.5",
    },
    typecheck: "vue-tsc --noEmit",
    build: "vue-tsc --noEmit && vite build",
  },
  svelte: {
    label: "Svelte 5",
    entry: "/src/main.ts",
    dependencies: {
      svelte: "^5.35.0",
    },
    devDependencies: {
      "@sveltejs/vite-plugin-svelte": "^6.0.0",
      "@tsconfig/svelte": "^5.0.5",
      "svelte-check": "^4.3.0",
      typescript: "^5.9.3",
      vite: "^8.4.6",
    },
    typecheck: "svelte-check --tsconfig ./tsconfig.json",
    build: "svelte-check --tsconfig ./tsconfig.json && vite build",
  },
  solid: {
    label: "Solid",
    entry: "/src/main.tsx",
    dependencies: {
      "solid-js": "^1.9.5",
    },
    devDependencies: {
      typescript: "^5.9.3",
      vite: "^8.4.6",
      "vite-plugin-solid": "^2.11.6",
    },
    typecheck: "tsc --noEmit",
    build: "tsc --noEmit && vite build",
  },
});

const PACKAGE_MANAGER_COMMANDS = Object.freeze({
  npm: {
    install: "npm install",
    runDev: "npm run dev",
    runBuild: "npm run build",
  },
  bun: {
    install: "bun install",
    runDev: "bun run dev",
    runBuild: "bun run build",
  },
  pnpm: {
    install: "pnpm install",
    runDev: "pnpm dev",
    runBuild: "pnpm build",
  },
  yarn: {
    install: "yarn install",
    runDev: "yarn dev",
    runBuild: "yarn build",
  },
});

function readOwnVersion() {
  try {
    const manifest = JSON.parse(readFileSync(join(PACKAGE_ROOT, "package.json"), "utf8"));
    if (typeof manifest.version === "string" && manifest.version.length > 0) {
      return manifest.version;
    }
  } catch {
    // Fall back to the last known release version.
  }
  return "0.1.0";
}

function helpText() {
  return [
    "create-bloody-web - scaffold a bloody-web desktop application",
    "",
    "Usage:",
    "  npm create bloody-web@latest -- <dir> [options]",
    "  bun create bloody-web <dir> [options]",
    "  pnpm create bloody-web <dir> [options]",
    "  yarn create bloody-web <dir> [options]",
    "  create-bloody-web <dir> [options]",
    "",
    "Options:",
    `  -t, --template <name>   ${TEMPLATES.join(" | ")} (default: vanilla)`,
    `      --pm <name>         ${PACKAGE_MANAGERS.join(" | ")} (default: npm)`,
    "      --name <name>       Package name (default: target directory name)",
    "      --identifier <id>   Reverse-domain app identifier (default: com.example.<name>)",
    "  -y, --yes               Accept defaults without prompting",
    "  -h, --help              Show this help",
    "  -v, --version           Show the create-bloody-web version",
    "",
  ].join("\n");
}

export function parseArgs(argv) {
  const options = {
    target: null,
    template: null,
    pm: null,
    identifier: null,
    name: null,
    yes: false,
    help: false,
    version: false,
  };
  const positional = [];
  for (let index = 0; index < argv.length; index += 1) {
    const arg = argv[index];
    if (arg === "--") {
      continue;
    }
    if (arg === "--yes" || arg === "-y") {
      options.yes = true;
      continue;
    }
    if (arg === "--help" || arg === "-h") {
      options.help = true;
      continue;
    }
    if (arg === "--version" || arg === "-v" || arg === "-V") {
      options.version = true;
      continue;
    }
    const equalsIndex = arg.startsWith("-") ? arg.indexOf("=") : -1;
    const flag = equalsIndex >= 0 ? arg.slice(0, equalsIndex) : arg;
    let value = equalsIndex >= 0 ? arg.slice(equalsIndex + 1) : null;
    if (
      flag === "--template" ||
      flag === "-t" ||
      flag === "--pm" ||
      flag === "--identifier" ||
      flag === "--name"
    ) {
      const key = flag === "--template" || flag === "-t" ? "template" : flag.slice(2);
      if (value === null) {
        if (index + 1 >= argv.length) {
          throw new Error(`${flag} requires a value`);
        }
        index += 1;
        value = argv[index];
      }
      if (value.length === 0) {
        throw new Error(`${flag} requires a non-empty value`);
      }
      options[key] = value;
      continue;
    }
    if (arg.startsWith("-")) {
      throw new Error(`unknown option: ${arg}`);
    }
    positional.push(arg);
  }
  if (positional.length > 1) {
    throw new Error("expected at most one target directory");
  }
  options.target = positional[0] ?? null;
  return options;
}

export function normalizeProjectName(input) {
  if (typeof input !== "string" || input.trim().length === 0) {
    throw new Error("project name must not be empty");
  }
  const name = input.trim().toLowerCase();
  if (name.length > 214) {
    throw new Error("project name must be 214 characters or fewer");
  }
  if (name === "node_modules" || name === "favicon.ico") {
    throw new Error("project name is reserved");
  }
  const scoped = /^@[a-z0-9][a-z0-9._-]*\/[a-z0-9][a-z0-9._-]*$/.test(name);
  const unscoped = /^[a-z0-9][a-z0-9._-]*$/.test(name);
  if (!scoped && !unscoped) {
    throw new Error(
      "project name must contain only lowercase letters, digits, hyphens, dots, or underscores",
    );
  }
  return name;
}

export function validateIdentifier(identifier) {
  if (
    typeof identifier !== "string" ||
    identifier.length === 0 ||
    identifier.length > 155 ||
    !/^[A-Za-z0-9-]+(\.[A-Za-z0-9-]+)+$/.test(identifier)
  ) {
    throw new Error("identifier must be a reverse-domain name such as com.example.app");
  }
  for (const label of identifier.split(".")) {
    if (label.length === 0 || label.startsWith("-") || label.endsWith("-")) {
      throw new Error("identifier labels must not be empty or start or end with a hyphen");
    }
  }
  return identifier;
}

export function defaultIdentifier(projectName) {
  const base = projectName.includes("/") ? projectName.split("/")[1] : projectName;
  const label = base.replace(/[^A-Za-z0-9]/g, "").toLowerCase() || "app";
  return `com.example.${label}`;
}

export function productNameFrom(projectName) {
  const base = projectName.includes("/") ? projectName.split("/")[1] : projectName;
  const parts = base.split(/[-_.]+/).filter((part) => part.length > 0);
  if (parts.length === 0) {
    return "Bloody App";
  }
  return parts
    .map((part) => part.charAt(0).toUpperCase() + part.slice(1))
    .join(" ");
}

export function bloodNamespaceFrom(projectName) {
  const base = projectName.includes("/") ? projectName.split("/")[1] : projectName;
  const cleaned = base
    .replace(/[^A-Za-z0-9]+/g, "_")
    .replace(/^_+|_+$/g, "")
    .toLowerCase();
  const candidate = cleaned.length > 0 ? cleaned : "app";
  return /^[0-9]/.test(candidate) ? `app_${candidate}` : candidate;
}

function listFiles(directory, prefix = "") {
  const output = [];
  const entries = readdirSync(directory, { withFileTypes: true }).sort((left, right) =>
    left.name.localeCompare(right.name),
  );
  for (const entry of entries) {
    const relativePath = prefix.length > 0 ? `${prefix}/${entry.name}` : entry.name;
    const fullPath = join(directory, entry.name);
    if (entry.isDirectory()) {
      output.push(...listFiles(fullPath, relativePath));
    } else {
      output.push(relativePath);
    }
  }
  return output;
}

function renderText(text, replacements) {
  let output = text;
  for (const [token, value] of Object.entries(replacements)) {
    output = output.split(`{{${token}}}`).join(value);
  }
  return output;
}

function copyTemplateTree(sourceDirectory, targetDirectory, replacements) {
  for (const relativePath of listFiles(sourceDirectory)) {
    const sourcePath = join(sourceDirectory, relativePath);
    const destinationPath = join(targetDirectory, relativePath);
    mkdirSync(dirname(destinationPath), { recursive: true });
    const content = readFileSync(sourcePath, "utf8");
    writeFileSync(destinationPath, renderText(content, replacements), "utf8");
  }
}

function writeTextFile(root, relativePath, content) {
  const destinationPath = join(root, relativePath);
  mkdirSync(dirname(destinationPath), { recursive: true });
  writeFileSync(destinationPath, content, "utf8");
}

export function buildPackageJson({ projectName, template }) {
  const meta = TEMPLATE_META[template];
  return {
    name: projectName,
    private: true,
    version: "0.1.0",
    type: "module",
    description: `${meta.label} starter application for bloody-web.`,
    engines: {
      node: ">=22.18.0",
    },
    scripts: {
      dev: "vite",
      build: meta.build,
      preview: "vite preview",
      typecheck: meta.typecheck,
      bloody: "bloody-web",
      "bloody:dev": "bloody-web dev",
      "bloody:build": "bloody-web build",
    },
    dependencies: {
      "@bloody-web/api": "^0.1.0",
      ...meta.dependencies,
    },
    devDependencies: {
      "@bloody-web/cli": "^0.1.0",
      ...meta.devDependencies,
    },
  };
}

export function buildBloodyWebConfig({ productName, identifier, pm, namespace }) {
  const commands = PACKAGE_MANAGER_COMMANDS[pm];
  return {
    $schema: SCHEMA_URL,
    productName,
    version: "0.1.0",
    identifier,
    build: {
      beforeDevCommand: commands.runDev,
      beforeBuildCommand: commands.runBuild,
      devUrl: "http://localhost:5173",
      frontendDist: "dist",
      entry: `${namespace}.main`,
    },
    app: {
      windows: [
        {
          label: "main",
          title: productName,
          width: 1024,
          height: 768,
          minWidth: 640,
          minHeight: 480,
          resizable: true,
          fullscreen: false,
        },
      ],
      security: {
        csp: "default-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self' data:; connect-src 'self' ipc: http://ipc.localhost",
        allowedOrigins: [
          "bloody://localhost",
          "https://bloody.localhost",
          "http://localhost:5173",
        ],
      },
      macOSPrivateApi: false,
    },
    bundle: {
      active: true,
      targets: "all",
    },
    plugins: {},
  };
}

function buildPackageBlood({ productName, namespace }) {
  return [
    `// Manifest for the ${productName} starter application with explicit capability declarations.`,
    "Package {",
    `    name: "${namespace}"`,
    '    version: "0.1.0"',
    "    caps: []",
    "    test_caps: []",
    "    deps: [",
    '        Dep { name: "web_core" }',
    '        Dep { name: "web_host", allow_ffi: true }',
    "    ]",
    "}",
    "",
  ].join("\n");
}

function buildMainBlood({ namespace }) {
  return [
    `// Starter Blood backend for ${namespace} exposing a ping command to the frontend.`,
    `namespace ${namespace}`,
    "",
    "priv fn ping_handler(call: web_core.IpcCall) -> web_core.HandlerOutcome {",
    "    let _ = call",
    '    web_core.HandlerOutcome.Ok { body: "\\"pong\\"" }',
    "}",
    "",
    "pub fn register_commands() -> web_core.CommandRegistry {",
    "    let commands = web_core.CommandRegistry.new()",
    '    let _ = commands.register_public("ping", .None, ping_handler)',
    "    commands",
    "}",
    "",
    "pub fn main() -> u8 {",
    "    let commands = register_commands()",
    "    if commands.len() == 0 {",
    "        return 1",
    "    }",
    "    0",
    "}",
    "",
  ].join("\n");
}

function buildReadme({ projectName, productName, template, pm }) {
  const meta = TEMPLATE_META[template];
  const commands = PACKAGE_MANAGER_COMMANDS[pm];
  return [
    `# ${productName}`,
    "",
    `Scaffolded with \`create-bloody-web\` using the ${meta.label} template and ${pm}.`,
    "",
    "## Commands",
    "",
    "```sh",
    commands.install,
    commands.runDev,
    commands.runBuild,
    "```",
    "",
    "## Project Layout",
    "",
    "- `index.html` and `src/` - starter frontend wired to `@bloody-web/api`.",
    "- `src-blood/package.blood` and `src-blood/main.blood` - Blood backend and ping command.",
    `- \`bloody-web.json\` - application manifest validated by the published JSON Schema (${SCHEMA_URL}).`,
    `- \`package.json\` - npm manifest for \`${projectName}\` with the \`bloody-web\` CLI script.`,
    "",
  ].join("\n");
}

function buildGitignore() {
  return ["node_modules/", "dist/", "build/", ".blood/", ".DS_Store", "*.log", ""].join("\n");
}

export function scaffoldProject(options) {
  const {
    targetDir,
    projectName,
    template,
    pm,
    identifier = defaultIdentifier(projectName),
    productName = productNameFrom(projectName),
  } = options;

  if (!TEMPLATES.includes(template)) {
    throw new Error(`unknown template: ${template}; expected one of ${TEMPLATES.join(", ")}`);
  }
  if (!PACKAGE_MANAGERS.includes(pm)) {
    throw new Error(
      `unknown package manager: ${pm}; expected one of ${PACKAGE_MANAGERS.join(", ")}`,
    );
  }
  validateIdentifier(identifier);

  const resolvedTarget = resolve(targetDir);
  if (existsSync(resolvedTarget)) {
    if (!statSync(resolvedTarget).isDirectory()) {
      throw new Error(`target path is not a directory: ${resolvedTarget}`);
    }
    if (readdirSync(resolvedTarget).length > 0) {
      throw new Error(`target directory is not empty: ${resolvedTarget}`);
    }
  } else {
    mkdirSync(resolvedTarget, { recursive: true });
  }

  const namespace = bloodNamespaceFrom(projectName);
  const replacements = {
    PRODUCT_NAME: productName,
    PROJECT_NAME: projectName,
    IDENTIFIER: identifier,
    NAMESPACE: namespace,
  };

  copyTemplateTree(join(TEMPLATE_ROOT, "_shared"), resolvedTarget, replacements);
  copyTemplateTree(join(TEMPLATE_ROOT, template), resolvedTarget, replacements);

  writeTextFile(
    resolvedTarget,
    "package.json",
    `${JSON.stringify(buildPackageJson({ projectName, template }), null, 2)}\n`,
  );
  writeTextFile(
    resolvedTarget,
    "bloody-web.json",
    `${JSON.stringify(buildBloodyWebConfig({ productName, identifier, pm, namespace }), null, 2)}\n`,
  );
  writeTextFile(
    resolvedTarget,
    "src-blood/package.blood",
    buildPackageBlood({ productName, namespace }),
  );
  writeTextFile(resolvedTarget, "src-blood/main.blood", buildMainBlood({ namespace }));
  writeTextFile(
    resolvedTarget,
    "README.md",
    buildReadme({ projectName, productName, template, pm }),
  );
  writeTextFile(resolvedTarget, ".gitignore", buildGitignore());

  const generatedFiles = [
    "package.json",
    "bloody-web.json",
    "src-blood/package.blood",
    "src-blood/main.blood",
    "README.md",
    ".gitignore",
    ...listFiles(join(TEMPLATE_ROOT, "_shared")),
    ...listFiles(join(TEMPLATE_ROOT, template)),
  ];

  return {
    targetDir: resolvedTarget,
    projectName,
    productName,
    identifier,
    namespace,
    template,
    pm,
    files: Array.from(new Set(generatedFiles)).sort(),
  };
}

async function ask(rl, question, fallback) {
  const answer = await rl.question(`${question} (${fallback}): `);
  const trimmed = answer.trim();
  return trimmed.length > 0 ? trimmed : fallback;
}

async function main() {
  const options = parseArgs(process.argv.slice(2));
  if (options.help) {
    process.stdout.write(helpText());
    return;
  }
  if (options.version) {
    process.stdout.write(`${readOwnVersion()}\n`);
    return;
  }

  let targetInput = options.target;
  let nameInput = options.name;
  let templateInput = options.template;
  let pmInput = options.pm;
  let identifierInput = options.identifier;

  if (
    !options.yes &&
    process.stdin.isTTY === true &&
    process.env.CI !== "1" &&
    process.env.CI !== "true" &&
    (targetInput === null || nameInput === null || templateInput === null || pmInput === null || identifierInput === null)
  ) {
    const rl = createInterface({ input: process.stdin, output: process.stdout });
    try {
      if (nameInput === null) {
        const defaultName =
          targetInput !== null ? basename(resolve(targetInput)) : "bloody-app";
        nameInput = await ask(rl, "Project name", defaultName);
      }
      if (targetInput === null) {
        targetInput = await ask(rl, "Target directory", nameInput);
      }
      if (templateInput === null) {
        templateInput = await ask(rl, `Template (${TEMPLATES.join("/")})`, "vanilla");
      }
      if (pmInput === null) {
        pmInput = await ask(rl, `Package manager (${PACKAGE_MANAGERS.join("/")})`, "npm");
      }
      if (identifierInput === null) {
        identifierInput = await ask(rl, "Identifier", defaultIdentifier(nameInput));
      }
    } finally {
      rl.close();
    }
  }

  const projectName = normalizeProjectName(
    nameInput ?? (targetInput !== null ? basename(resolve(targetInput)) : "bloody-app"),
  );
  const template = templateInput ?? "vanilla";
  const pm = pmInput ?? "npm";
  const identifier = validateIdentifier(identifierInput ?? defaultIdentifier(projectName));
  const directoryName = projectName.includes("/")
    ? projectName.split("/")[1]
    : projectName;
  const targetDir = resolve(targetInput ?? directoryName);

  const result = scaffoldProject({
    targetDir,
    projectName,
    template,
    pm,
    identifier,
    productName: productNameFrom(projectName),
  });

  const commands = PACKAGE_MANAGER_COMMANDS[pm];
  const displayTarget = relative(process.cwd(), result.targetDir) || ".";
  process.stdout.write(
    [
      `Created ${result.projectName} in ${displayTarget}`,
      "",
      `Template: ${TEMPLATE_META[template].label}`,
      `Package manager: ${pm}`,
      `Identifier: ${result.identifier}`,
      "",
      "Next steps:",
      `  cd ${displayTarget}`,
      `  ${commands.install}`,
      `  ${commands.runDev}`,
      `  ${pm === "npm" ? "npm run bloody -- --help" : `${pm} bloody -- --help`}`,
      "",
    ].join("\n"),
  );
}

function isEntryPoint() {
  if (process.argv[1] === undefined) {
    return false;
  }
  try {
    return resolve(process.argv[1]) === resolve(fileURLToPath(import.meta.url));
  } catch {
    return false;
  }
}

if (isEntryPoint()) {
  main().catch((error) => {
    const message = error instanceof Error ? error.message : String(error);
    process.stderr.write(`create-bloody-web: ${message}\n`);
    process.exitCode = 1;
  });
}
