import { AGENDAS, type HouseDef } from '../src/data/houses';

/** The four houses hand-made test states use, so tests can name them. */
function house(name: string, agenda: string, color: string, aggression: number, cunning: number): HouseDef {
  const a = AGENDAS.find((x) => x.id === agenda)!;
  return { id: name.toLowerCase(), name: `House ${name}`, color, wants: [...a.wants], agenda: a.name, agendaText: a.text, laws: a.laws, aggression, cunning, focus: [...a.focus] };
}

export const TEST_HOUSES: HouseDef[] = [
  house('Okafor', 'industrialists', '#3e9d6a', 0.3, 0.4),
  house('Lindqvist', 'stewards', '#5b82c9', 0.1, 0.2),
  house('Sato', 'technocrats', '#c95b63', 0.2, 0.5),
  house('Demir', 'militarists', '#9b6bd1', 0.6, 0.3),
];
