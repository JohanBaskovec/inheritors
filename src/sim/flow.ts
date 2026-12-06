import { RESOURCES, RESOURCE_IDS, type ResourceId } from '../data/resources';
import type { Network } from './network';
import type { Stock } from './state';

const lower = (r: ResourceId) => RESOURCES[r].name.toLowerCase();

/**
 * Goods inside one network during a season. Each site keeps its own pool;
 * taking goods from another site uses the network's freight capacity.
 * Power is shared across the whole network and doesn't use freight.
 */
export class NetFlow {
  readonly pools: Stock[];
  power = 0;
  freightUsed = 0;
  private siteOf = new Map<number, number>();

  constructor(
    readonly net: Network,
    stockAt: (index: number) => Stock,
  ) {
    this.pools = net.sites.map((site) => {
      const pool: Stock = {};
      for (const i of site) {
        for (const [r, n] of Object.entries(stockAt(i))) pool[r as ResourceId] = (pool[r as ResourceId] ?? 0) + n;
      }
      return pool;
    });
    net.sites.forEach((site, k) => site.forEach((i) => this.siteOf.set(i, k)));
  }

  get freightLeft(): number {
    return this.net.capacity - this.freightUsed;
  }

  site(index: number): number {
    return this.siteOf.get(index)!;
  }

  local(site: number, r: ResourceId): number {
    return this.pools[site][r] ?? 0;
  }

  /** Units of a good held at the network's other sites. */
  remote(site: number, r: ResourceId): number {
    return this.pools.reduce((sum, p, k) => sum + (k === site ? 0 : p[r] ?? 0), 0);
  }

  total(r: ResourceId): number {
    return r === 'power' ? this.power : this.pools.reduce((sum, p) => sum + (p[r] ?? 0), 0);
  }

  /** How many of a good a building at `site` can get right now, counting freight. */
  reachable(site: number, r: ResourceId): number {
    return this.local(site, r) + Math.min(this.remote(site, r), this.freightLeft);
  }

  /** Why these inputs can't be met at a site, or null if they can. */
  check(site: number, inputs: Stock): string | null {
    let freight = 0;
    let firstRemote: ResourceId | null = null;
    for (const r of RESOURCE_IDS) {
      const need = inputs[r] ?? 0;
      if (!need) continue;
      if (r === 'power') {
        if (need > this.power) return `needs ${need} power, has ${this.power}`;
        continue;
      }
      const local = this.local(site, r);
      const all = local + this.remote(site, r);
      if (need > all) return `needs ${need} ${lower(r)}, has ${all}`;
      if (need > local) {
        freight += need - local;
        firstRemote ??= r;
      }
    }
    if (freight > this.freightLeft && firstRemote) {
      return `needs ${inputs[firstRemote]} ${lower(firstRemote)}, roads full (${this.local(site, firstRemote)} on site)`;
    }
    return null;
  }

  /** Takes goods for a site: its own first, then other sites by road. */
  take(site: number, r: ResourceId, n: number) {
    if (r === 'power') {
      this.power -= n;
      return;
    }
    const local = Math.min(this.local(site, r), n);
    if (local) this.pools[site][r]! -= local;
    let rest = n - local;
    this.freightUsed += rest;
    for (let k = 0; k < this.pools.length && rest > 0; k++) {
      if (k === site) continue;
      const t = Math.min(this.pools[k][r] ?? 0, rest);
      if (t) {
        this.pools[k][r]! -= t;
        rest -= t;
      }
    }
  }

  put(site: number, r: ResourceId, n: number) {
    if (!n) return;
    if (r === 'power') this.power += n;
    else this.pools[site][r] = (this.pools[site][r] ?? 0) + n;
  }
}
