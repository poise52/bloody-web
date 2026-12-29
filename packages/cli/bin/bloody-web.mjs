#!/usr/bin/env node
import { spawn, spawnSync } from "node:child_process";
import { accessSync, constants, realpathSync, statSync } from "node:fs";
import { createRequire } from "node:module";
import { constants as osConstants } from "node:os";
import { delimiter, dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

export const PLATFORM_PACKAGES = Object.freeze({
  "darwin-arm64": "@bloody-web/cli-darwin-arm64",
  "darwin-x64": "@bloody-web/cli-darwin-x64",
  "linux-x64": "@bloody-web/cli-linux-x64-gnu",
  "linux-arm64": "@bloody-web/cli-linux-arm64-gnu",
  "win32-x64": "@bloody-web/cli-win32-x64-msvc",
});

const DEFAULT_REPO_ROOT = fileURLToPath(new URL("../../../", import.meta.url));

function isFile(filePath) {
  try {
    return statSync(filePath).isFile();
  } catch {
    return false;
  }
}

function isExecutableFile(filePath, platform) {
  if (!isFile(filePath)) {
    return false;
  }
  if (platform === "win32") {
    return true;
  }
  try {
    accessSync(filePath, constants.X_OK);
    return true;
  } catch {
    return false;
  }
}

export function platformBinaryPackage(platform = process.platform, arch = process.arch) {
  const key = `${platform}-${arch}`;
  if (!Object.prototype.hasOwnProperty.call(PLATFORM_PACKAGES, key)) {
    return null;
  }
  return PLATFORM_PACKAGES[key];
}

export function binaryFileName(platform = process.platform) {
  return platform === "win32" ? "bloody-web.exe" : "bloody-web";
}

export function resolvePlatformPackageBinary(packageName, platform, requireFn) {
  if (typeof packageName !== "string" || packageName.length === 0) {
    return null;
  }
  const fileName = binaryFileName(platform);
  const candidates = [];
  try {
    candidates.push(requireFn.resolve(packageName));
  } catch {
    // Optional platform package is not installed for this host.
  }
  try {
    const packageJsonPath = requireFn.resolve(`${packageName}/package.json`);
    candidates.push(join(dirname(packageJsonPath), fileName));
  } catch {
    // Package manifest is unavailable, try the next resolution strategy.
  }
  try {
    candidates.push(requireFn.resolve(`${packageName}/${fileName}`));
  } catch {
    // Direct binary subpath is unavailable, try the next resolution strategy.
  }
  for (const candidate of candidates) {
    if (isFile(candidate)) {
      return candidate;
    }
  }
  return null;
}

function findBloodExecutable(env, platform) {
  const executableName = platform === "win32" ? "blood.exe" : "blood";
  const pathValue = env.PATH ?? env.Path ?? "";
  for (const directory of pathValue.split(delimiter)) {
    if (directory.length === 0) {
      continue;
    }
    const candidate = join(directory, executableName);
    if (isExecutableFile(candidate, platform)) {
      return candidate;
    }
  }
  return null;
}

export function buildLocalCli({ repoRoot, env, platform, outputPath }) {
  const packageManifest = join(repoRoot, "cli", "package.blood");
  if (!isFile(packageManifest)) {
    return null;
  }
  const bloodBinary = findBloodExecutable(env, platform);
  if (bloodBinary === null) {
    return null;
  }
  const result = spawnSync(bloodBinary, ["build", "cli.main", "-o", outputPath], {
    cwd: repoRoot,
    env,
    stdio: "inherit",
  });
  if (result.error !== undefined && result.error !== null) {
    throw new Error(`failed to launch blood for local CLI build: ${result.error.message}`);
  }
  if (result.status !== 0) {
    throw new Error(`blood build cli.main exited with status ${result.status ?? "unknown"}`);
  }
  if (isFile(outputPath)) {
    return outputPath;
  }
  if (platform === "win32") {
    const windowsOutput = `${outputPath}.exe`;
    if (isFile(windowsOutput)) {
      return windowsOutput;
    }
  }
  throw new Error(`blood build cli.main did not produce ${outputPath}`);
}

export function resolveBinaryPath(options = {}) {
  const env = options.env ?? process.env;
  const platform = options.platform ?? process.platform;
  const arch = options.arch ?? process.arch;
  const repoRoot = options.repoRoot ?? DEFAULT_REPO_ROOT;
  const requireFn = options.require ?? createRequire(import.meta.url);
  const buildFn = options.build ?? buildLocalCli;

  const override = env.BLOODY_WEB_CLI_BIN;
  if (typeof override === "string" && override.trim().length > 0) {
    if (!isFile(override)) {
      throw new Error(`BLOODY_WEB_CLI_BIN does not point to an existing file: ${override}`);
    }
    return override;
  }

  const packageName = platformBinaryPackage(platform, arch);
  if (packageName !== null) {
    const packageBinary = resolvePlatformPackageBinary(packageName, platform, requireFn);
    if (packageBinary !== null) {
      return packageBinary;
    }
  }

  const devBinary = join(repoRoot, "build", "bloody-web");
  if (isFile(devBinary)) {
    return devBinary;
  }
  if (platform === "win32") {
    const windowsDevBinary = `${devBinary}.exe`;
    if (isFile(windowsDevBinary)) {
      return windowsDevBinary;
    }
  }

  const builtBinary = buildFn({ repoRoot, env, platform, outputPath: devBinary });
  if (typeof builtBinary === "string" && isFile(builtBinary)) {
    return builtBinary;
  }

  const platformDescription = packageName ?? `${platform}-${arch} (unsupported)`;
  throw new Error(
    `unable to locate the bloody-web binary; tried BLOODY_WEB_CLI_BIN, optional package ${platformDescription}, and ${devBinary}. Install a supported @bloody-web/cli platform package or build the CLI with \`blood build cli.main -o build/bloody-web\`.`,
  );
}

export function launchBinary(binaryPath, args = process.argv.slice(2), options = {}) {
  const spawnFn = options.spawn ?? spawn;
  const processRef = options.process ?? process;
  const child = spawnFn(binaryPath, args, { stdio: "inherit" });
  const forwardedSignals = ["SIGINT", "SIGTERM", "SIGHUP"];
  const handlers = new Map();

  for (const signal of forwardedSignals) {
    const handler = () => {
      if (!child.killed) {
        try {
          child.kill(signal);
        } catch {
          // Child may have exited between the signal and the kill call.
        }
      }
    };
    handlers.set(signal, handler);
    processRef.on(signal, handler);
  }

  const cleanup = () => {
    for (const [signal, handler] of handlers) {
      processRef.removeListener(signal, handler);
    }
  };

  return new Promise((resolve, reject) => {
    child.on("error", (error) => {
      cleanup();
      reject(error);
    });
    child.on("exit", (code, signal) => {
      cleanup();
      if (signal !== null) {
        const signalNumber = osConstants.signals[signal] ?? 0;
        resolve(128 + signalNumber);
        return;
      }
      resolve(code ?? 1);
    });
  });
}

async function main() {
  try {
    const binaryPath = resolveBinaryPath();
    const exitCode = await launchBinary(binaryPath, process.argv.slice(2));
    process.exitCode = exitCode;
  } catch (error) {
    const message = error instanceof Error ? error.message : String(error);
    process.stderr.write(`bloody-web: ${message}\n`);
    process.exitCode = 1;
  }
}

function isEntryPoint() {
  if (process.argv[1] === undefined) {
    return false;
  }
  try {
    return realpathSync(process.argv[1]) === realpathSync(fileURLToPath(import.meta.url));
  } catch {
    return false;
  }
}

if (isEntryPoint()) {
  await main();
}
