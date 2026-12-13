import libbooengine from 'libbooengine.so';
import { SurfaceXComponentController } from '../entryability/SurfaceXComponentController';

@Entry
@Component
struct Index {
  @State message: string = 'Hello World';
  private surfaceController: SurfaceXComponentController = new SurfaceXComponentController();

  build() {
    RelativeContainer() {
      //添加 XComponent 组件用于获取 OHNativeWindow
      XComponent({
        id: 'vulkan_xcomponent',
        type: XComponentType.SURFACE,
        controller: this.surfaceController,
      })
        .height('100%')
        .width('100%')
        .width('100%')
        .onTouch((event: TouchEvent) => {
          const touch = event.touches[0];
          if (!touch) return;
          let x:number= touch.x;
          let y:number = touch.y;
          let action:number = event.type; // 'down' | 'move' | 'up' | 'cancel'
          x = this.getUIContext().vp2px(x);
          y = this.getUIContext().vp2px(y);
          this.surfaceController.onTouch(action,x,y);
        })
    }
    .height('100%')
    .width('100%')
  }
}
