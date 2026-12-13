import { AbilityConstant, ConfigurationConstant, UIAbility, Want } from '@kit.AbilityKit';
import { hilog } from '@kit.PerformanceAnalysisKit';
import { window } from '@kit.ArkUI';
import { BooEngineSdk } from '../booengine/BooEngineSdk';

const DOMAIN = 0x0000;

export default class EntryAbility extends UIAbility {
  //当应用第一次启动时调用
  onCreate(want: Want, launchParam: AbilityConstant.LaunchParam): void {
    try {
      this.context.getApplicationContext().setColorMode(ConfigurationConstant.ColorMode.COLOR_MODE_NOT_SET);
      BooEngineSdk.getInstance().init("TowersRising",this.context.resourceManager,this.context.filesDir);
    } catch (err) {
      hilog.error(DOMAIN, 'BooEngine', '[Boo:EntryAbility]::Failed to set colorMode. Cause: %{public}s', JSON.stringify(err));
    }
    hilog.info(DOMAIN, 'BooEngine', '[Boo:EntryAbility]::Ability onCreate');
  }
  //应用被销毁时
  onDestroy(): void {
    hilog.info(DOMAIN, 'BooEngine', '[Boo:EntryAbility]::Ability onDestroy');
  }

  //创建窗口时
  async onWindowStageCreate(windowStage: window.WindowStage): Promise<void> {
    hilog.info(DOMAIN, 'BooEngine', '[Boo:EntryAbility]::Ability onWindowStageCreate');

    try {
      const mainWindow = windowStage.getMainWindowSync();
      await mainWindow.setWindowLayoutFullScreen(true);
      await mainWindow.setSpecificSystemBarEnabled('status', false);
      await mainWindow.setSpecificSystemBarEnabled('navigationIndicator', false);
    } catch (err) {
      hilog.error(DOMAIN, 'BooEngine', '[Boo:EntryAbility]::Failed to configure full-screen window. Cause: %{public}s', JSON.stringify(err));
    }

    windowStage.loadContent('pages/Index', (err) => {
      if (err.code) {
        hilog.error(DOMAIN, 'BooEngine', '[Boo:EntryAbility]::Failed to load the content. Cause: %{public}s', JSON.stringify(err));
        return;
      }
      hilog.info(DOMAIN, 'BooEngine', '[Boo:EntryAbility]::Succeeded in loading the content.');
    });
  }
  //窗口销毁时（释放资源）
  onWindowStageDestroy(): void {
    // Main window is destroyed, release UI related resources
    hilog.info(DOMAIN, 'BooEngine', '[Boo:EntryAbility]::Ability onWindowStageDestroy');
  }
  //应用从后台切换到前台（用户可见）
  onForeground(): void {
    // Ability has brought to foreground
    hilog.info(DOMAIN, 'BooEngine', '[Boo:EntryAbility]::Ability onForeground');
  }
  //应用从前台切到后台（用户按了Home键）
  onBackground(): void {
    // Ability has back to background
    hilog.info(DOMAIN, 'BooEngine', '[Boo:EntryAbility]::Ability onBackground');
  }
}
