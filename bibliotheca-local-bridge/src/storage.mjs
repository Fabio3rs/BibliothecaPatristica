import { randomUUID } from 'node:crypto';
import { readFile, mkdir, lstat, chmod, rename, unlink, writeFile } from 'node:fs/promises';
import { homedir } from 'node:os';
import path from 'node:path';

export const configDirectory = () => path.join(
  process.env.XDG_CONFIG_HOME || path.join(homedir(), '.config'),
  'bibliotheca-local-bridge',
);

// Use the actual user's configuration directory; never write near the package.
export class LocalStore {
  constructor(directory = configDirectory()) {
    this.directory = path.resolve(directory);
    this.filename = path.join(this.directory, 'state.json');
  }
  async ensureDirectory() {
    await mkdir(this.directory, { recursive: true, mode: 0o700 });
    const info = await lstat(this.directory);
    if (!info.isDirectory() || info.isSymbolicLink()) throw new Error('Unsafe credential directory.');
    if (process.platform !== 'win32') await chmod(this.directory, 0o700);
  }
  async read() {
    await this.ensureDirectory();
    let info;
    try { info = await lstat(this.filename); }
    catch (error) { if (error.code === 'ENOENT') return null; throw error; }
    if (!info.isFile() || info.isSymbolicLink()) throw new Error('Unsafe credential file.');
    if (process.platform !== 'win32' && (info.mode & 0o077)) throw new Error('Credential file permissions are too open (expected 0600).');
    const value = JSON.parse(await readFile(this.filename, 'utf8'));
    if (!value || value.version !== 1 || typeof value.hostId !== 'string') throw new Error('Invalid local credential state.');
    return value;
  }
  async write(state) {
    await this.ensureDirectory();
    const tmp = `${this.filename}.${randomUUID()}.tmp`;
    try {
      await writeFile(tmp, JSON.stringify(state, null, 2) + '\n', { flag: 'wx', mode: 0o600 });
      await rename(tmp, this.filename);
      if (process.platform !== 'win32') await chmod(this.filename, 0o600);
    } finally {
      await unlink(tmp).catch(error => { if (error.code !== 'ENOENT') throw error; });
    }
  }
  async initialize() {
    const current = await this.read();
    if (current) return current;
    const next = { version: 1, hostId: `urn:uuid:${randomUUID()}`, credentials: null };
    await this.write(next);
    return next;
  }
}
