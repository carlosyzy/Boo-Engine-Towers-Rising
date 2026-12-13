import libbooengine from 'libbooengine.so';
import { resourceManager } from "@kit.LocalizationKit";

export class BooEngineSdk {
  private static instance: BooEngineSdk | null = null;

  private constructor() {
  }

  public static getInstance(): BooEngineSdk {
    if (BooEngineSdk.instance == null) {
      BooEngineSdk.instance = new BooEngineSdk();
    }
    return BooEngineSdk.instance;
  }
  public init(name:string,resourceManager: resourceManager.ResourceManager,localCacheRoot:string): void {
    libbooengine.EngineInit(name,resourceManager,localCacheRoot);
  }

  public start() {
    libbooengine.EngineStart();
  }

  public stop() {
    libbooengine.EngineStop();
  }

  public destroy() {
    libbooengine.EngineDestroy();
  }

  public setSurface(surfaceId: string): void {
    libbooengine.EngineSetSurface(surfaceId);
  }

  public resizeSurface(surfaceId: string): void {
    libbooengine.EngineSurfaceResize();
  }

  public touchSurface(surfaceId: string, action: number, x: number, y: number): void {
    libbooengine.EngineSurfaceTouch(action,x,y);
  }

  public detroySurface(surfaceId: string): void {
    libbooengine.EngineSurfaceDestroy();
  }
}