import { resourceManager } from "@kit.LocalizationKit";

export const add: (a: number, b: number) => number;
export const EngineInit:(name:string,resourceManager: resourceManager.ResourceManager,localCacheRoot:string)=>void;
export const EngineStart:()=>void;
export const EngineStop:()=>void;
export const EngineDestroy:()=>void;
export const EngineSetSurface:(surfaceId: string)=>void;
export const EngineSurfaceResize:()=>void;
export const EngineSurfaceTouch:(action: number, x: number, y: number)=>void;
export const EngineSurfaceDestroy:()=>void;