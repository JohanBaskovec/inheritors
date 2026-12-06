// Colony laws, voted on by the council of houses. Each law has one option in
// force; the first option is in force when a campaign starts.

export interface LawOption {
  id: string;
  name: string;
  effect: string;
}

export interface LawDef {
  id: string;
  name: string;
  options: LawOption[];
}

export const LAWS: LawDef[] = [
  {
    id: 'tax',
    name: 'Trade tax',
    options: [
      { id: 'none', name: 'No tax', effect: 'Market sales are untaxed.' },
      { id: 'tithe', name: 'Tithe', effect: '10% of market sales go to the council, which pays each house 6 credits a season per seat.' },
      { id: 'levy', name: 'Heavy levy', effect: '20% of market sales go to the council, which pays each house 12 credits a season per seat.' },
    ],
  },
  {
    id: 'robotics',
    name: 'Robotics',
    options: [
      { id: 'free', name: 'Free', effect: 'Automation is unrestricted.' },
      { id: 'licensed', name: 'Licensed', effect: 'Automation upgrades cost 50% more credits.' },
      { id: 'banned', name: 'Banned', effect: 'No automated buildings: they run as mechanized.' },
    ],
  },
  {
    id: 'ai',
    name: 'Rights of AIs',
    options: [
      { id: 'advisors', name: 'Advisors', effect: 'Uploaded minds advise with half their skills.' },
      { id: 'restricted', name: 'Restricted', effect: 'Uploaded minds advise with a quarter of their skills.' },
      { id: 'banned', name: 'Banned', effect: 'No uploads; uploaded minds fall silent.' },
    ],
  },
  {
    id: 'undying',
    name: 'Rights of the undying',
    options: [
      { id: 'full', name: 'Full rights', effect: 'Robot-bodied ancestors may lead a house, command armies and marry.' },
      { id: 'limited', name: 'Limited', effect: 'The undying may not lead a house: a robot head hands power to the heir.' },
      { id: 'none', name: 'None', effect: 'No new robot bodies; the undying may not lead a house or command armies.' },
    ],
  },
  {
    id: 'war',
    name: 'Right of war',
    options: [
      { id: 'claims', name: 'Claims only', effect: 'A house may only declare war where it holds a claim.' },
      { id: 'open', name: 'Open', effect: 'Any house may declare war, at a cost in influence and goodwill.' },
    ],
  },
];

export const LAW_BY_ID = Object.fromEntries(LAWS.map((l) => [l.id, l]));

export function defaultLaws(): Record<string, string> {
  return Object.fromEntries(LAWS.map((l) => [l.id, l.options[0].id]));
}

/** What each law option does, as numbers. */
export const LAW_EFFECTS = {
  taxRate: { none: 0, tithe: 0.1, levy: 0.2 } as Record<string, number>,
  dividendPerSeat: { none: 0, tithe: 6, levy: 12 } as Record<string, number>,
  upgradeFactor: { free: 1, licensed: 1.5, banned: 1 } as Record<string, number>,
  advisorShare: { advisors: 0.5, restricted: 0.25, banned: 0 } as Record<string, number>,
};
