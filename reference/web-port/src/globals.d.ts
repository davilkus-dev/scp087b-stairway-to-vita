import type {SDK} from 'ysdk';
declare global { interface Window { YaGames: { init(): Promise<SDK> }; __scp:any; } }
