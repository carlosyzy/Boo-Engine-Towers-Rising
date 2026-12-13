import { BooEngineSdk } from "../booengine/BooEngineSdk";

export  class SurfaceXComponentController extends XComponentController {
  private _surfaceId: string = '';
  onSurfaceCreated(surfaceId: string): void {
    // 2. Surface创建成功，获取到surfaceId，传递给C++
    BooEngineSdk.getInstance().setSurface(surfaceId);
  }

  onSurfaceChanged(surfaceId: string, rect: SurfaceRect): void {
    BooEngineSdk.getInstance().resizeSurface(surfaceId);
  }
  onSurfaceDestroyed(surfaceId: string): void {
    BooEngineSdk.getInstance().detroySurface(surfaceId);
  }
  // ========== 触摸事件处理 ==========
  onTouch(action: number, x: number, y: number): void {
    // const action = event.type; // 'down' | 'move' | 'up' | 'cancel'
    switch (action) {
      case TouchType.Down:
        BooEngineSdk.getInstance().touchSurface(this._surfaceId,0,x,y);
        break;
      case TouchType.Move:
        BooEngineSdk.getInstance().touchSurface(this._surfaceId,2,x,y);
        break;
      case TouchType.Up:
        BooEngineSdk.getInstance().touchSurface(this._surfaceId,1,x,y);
        break;
      case TouchType.Cancel:
        BooEngineSdk.getInstance().touchSurface(this._surfaceId,3,x,y);
        break;
    }
  }
}