<?xml version="1.0" encoding="utf-8"?>
<!-- Removes from the heat output the two files that installer/Product.wxs authors by hand.
     Only the files in the root of the stage folder match; same names in subfolders stay. -->
<xsl:stylesheet version="1.0"
                xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
                xmlns:wix="http://schemas.microsoft.com/wix/2006/wi">
  <xsl:output method="xml" encoding="utf-8" indent="yes" />

  <xsl:key name="authored"
           match="wix:Component[wix:File/@Source='$(var.StageDir)\ModelShots.exe' or wix:File/@Source='$(var.StageDir)\config.ini']"
           use="@Id" />

  <xsl:template match="@*|node()">
    <xsl:copy>
      <xsl:apply-templates select="@*|node()" />
    </xsl:copy>
  </xsl:template>

  <xsl:template match="wix:Component[key('authored', @Id)]" />
  <xsl:template match="wix:ComponentRef[key('authored', @Id)]" />
</xsl:stylesheet>
