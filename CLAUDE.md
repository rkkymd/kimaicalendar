# 開発ルール

- ビルドは英数字だけのパスで行う(日本語や空白を含めない)。日本語を含むパスでは、Windowsで
  CMakeが異常終了したり、`qmlimportscanner` が文字化けしたパスを開けずに失敗したりする。
  例: `C:\work\Qt\...`
- Qtは 6.9.1 に揃える(Windows: MinGW 64-bit、Linux: Desktop gcc 64-bit)。
