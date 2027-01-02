// SPDX-License-Identifier: GPL-3.0-only
package cn.ckarfly.spfi

import android.content.Context
import android.content.res.Configuration
import android.os.Build
import java.util.Locale

fun Context.languageTag():String =
 if(Build.VERSION.SDK_INT>=33)getSystemService(android.app.LocaleManager::class.java).applicationLocales.toLanguageTags()
 else getSharedPreferences("relay",Context.MODE_PRIVATE).getString("uiLanguage","").orEmpty()

fun Context.localized():Context {
 if(Build.VERSION.SDK_INT>=33)return this
 val tag=languageTag()
 if(tag.isEmpty())return this
 val config=Configuration(resources.configuration)
 config.setLocale(Locale.forLanguageTag(tag))
 return createConfigurationContext(config)
}
