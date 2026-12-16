package com.codex.eduke32;

final class RendererConfig {
    static String setConfigValue(String config, String section, String key, String value) {
        String[] lines = config.split("\\r?\\n", -1);
        StringBuilder result = new StringBuilder();
        boolean foundSection = false;
        boolean inSection = false;
        boolean foundKey = false;
        for (int i = 0; i < lines.length; i++) {
            String line = lines[i];
            if (i == lines.length - 1 && line.isEmpty()) break;
            String trimmed = line.trim();
            if (trimmed.startsWith("[") && trimmed.endsWith("]")) {
                if (inSection && !foundKey) {
                    result.append(key).append(" = ").append(value).append('\n');
                    foundKey = true;
                }
                inSection = trimmed.substring(1, trimmed.length() - 1).equalsIgnoreCase(section);
                foundSection |= inSection;
            }
            if (inSection && trimmed.regionMatches(true, 0, key, 0, key.length())
                    && trimmed.length() > key.length()
                    && (trimmed.charAt(key.length()) == '=' || Character.isWhitespace(trimmed.charAt(key.length())))) {
                result.append(key).append(" = ").append(value).append('\n');
                foundKey = true;
            } else {
                result.append(line).append('\n');
            }
        }
        if (!foundSection) result.append("\n[").append(section).append("]\n");
        if (!foundKey) result.append(key).append(" = ").append(value).append('\n');
        return result.toString();
    }
}
